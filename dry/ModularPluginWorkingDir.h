#pragma once
// ModularPluginWorkingDir.h — RPCs de WorkingDir para ChocWebViewHost (JUCE-free).
// Traduce Source/Plugin/AbdmWebViewHelpers.h a std::filesystem + choc::json.
// Límite < 280 líneas.
#include "ModularPluginUtils.h"
#include <choc/text/choc_JSON.h>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace abd::axmod::dry {

inline bool readTextIfValidJsonObject(const std::filesystem::path& p, std::string& outJson) noexcept
{
    try
    {
        std::ifstream ifs(p, std::ios::binary);
        if (!ifs) return false;
        std::ostringstream ss;
        ss << ifs.rdbuf();
        const std::string raw = ss.str();
        const auto v = choc::json::parse(raw);
        if (!v.isObject()) return false;
        outJson = raw;
        return true;
    }
    catch (...) { return false; }
}

inline std::string readThumbDataUrl(const std::filesystem::path& assetDir) noexcept
{
    try
    {
        for (const char* name : { "thumb.webp", "thumb.png" })
        {
            const auto p = assetDir / name;
            std::error_code ec;
            if (!std::filesystem::is_regular_file(p, ec)) continue;
            std::ifstream ifs(p, std::ios::binary | std::ios::ate);
            if (!ifs) continue;
            const auto sz = ifs.tellg();
            if (sz <= 0 || sz > 4 * 1024 * 1024) continue;
            ifs.seekg(0, std::ios::beg);
            std::vector<std::uint8_t> bytes(static_cast<std::size_t>(sz));
            if (!ifs.read(reinterpret_cast<char*>(bytes.data()), sz)) continue;
            const std::string mime = (std::string_view(name) == "thumb.webp") ? "webp" : "png";
            return "\"data:image/" + mime + ";base64," + base64Encode(bytes.data(), bytes.size()) + "\"";
        }
    }
    catch (...) {}
    return "null";
}

// ---------- abdmLoadWorkingDirModules ----------
// Contrato: { ok, modules: [{ spec, thumbDataUrl, help }] }
inline std::string handleLoadWorkingDirModules(std::string_view dirArg) noexcept
{
    try
    {
        std::ostringstream os;
        os << "{\"ok\":true,\"modules\":[";
        bool first = true;
        const std::string trimmed(dirArg);
        if (!trimmed.empty() && trimmed.find("..") == std::string::npos)
        {
            const std::filesystem::path baseDir(trimmed);
            const std::filesystem::path modulesDir = baseDir / "Modules";
            std::error_code ec;
            if (std::filesystem::is_directory(baseDir, ec) && std::filesystem::is_directory(modulesDir, ec))
            {
                auto appendPkg = [&](const std::filesystem::path& jsonPath, const std::filesystem::path& assetDir)
                {
                    std::string specJson;
                    if (!readTextIfValidJsonObject(jsonPath, specJson)) return;
                    std::string thumbJson = "null";
                    std::string helpJson = "null";
                    if (!assetDir.empty())
                    {
                        thumbJson = readThumbDataUrl(assetDir);
                        std::string h;
                        if (readTextIfValidJsonObject(assetDir / "help.json", h)) helpJson = h;
                    }
                    if (!first) os << ',';
                    first = false;
                    os << "{\"spec\":" << specJson << ",\"thumbDataUrl\":" << thumbJson << ",\"help\":" << helpJson << '}';
                };

                for (const auto& entry : std::filesystem::directory_iterator(modulesDir, ec))
                {
                    if (ec) break;
                    if (entry.is_symlink(ec) || !entry.is_directory(ec)) continue;
                    const auto pkgDir = entry.path();
                    appendPkg(pkgDir / (pkgDir.filename().string() + ".module.json"), pkgDir);
                }
                for (const auto& entry : std::filesystem::directory_iterator(modulesDir, ec))
                {
                    if (ec) break;
                    if (entry.is_symlink(ec) || !entry.is_regular_file(ec)) continue;
                    const std::string fname = entry.path().filename().string();
                    if (fname.size() <= 12 || fname.compare(fname.size() - 12, 12, ".module.json") != 0) continue;
                    appendPkg(entry.path(), {});
                }
            }
        }
        os << "]}";
        return os.str();
    }
    catch (...) { return R"({"ok":false,"modules":[]})"; }
}

// ---------- abdmSaveWorkingDirFile ----------
inline std::string handleSaveWorkingDirFile(std::string_view payload) noexcept
{
    try
    {
        const auto parsed = choc::json::parse(payload);
        if (!parsed.isObject()) return R"({"ok":false,"error":"invalid_payload"})";
        const std::string dir = parsed["dir"].getWithDefault<std::string>("");
        const std::string relative = parsed["path"].getWithDefault<std::string>("");
        const std::string content = parsed["content"].getWithDefault<std::string>("");
        if (dir.empty() || relative.empty()) return R"({"ok":false,"error":"missing_path"})";
        std::error_code ec;
        const std::filesystem::path baseDir(dir);
        if (!std::filesystem::is_directory(baseDir, ec)) return R"({"ok":false,"error":"missing_dir"})";
        std::filesystem::path target;
        std::string relGeneric;
        if (!resolveContainedPath(baseDir, relative, target, relGeneric)) return R"({"ok":false,"error":"unsafe_path"})";
        std::filesystem::create_directories(target.parent_path(), ec);
        if (ec) return R"({"ok":false,"error":"write_failed"})";
        std::ofstream ofs(target, std::ios::binary | std::ios::trunc);
        if (!ofs) return R"({"ok":false,"error":"write_failed"})";
        ofs << content;
        return "{\"ok\":true,\"file\":\"" + jsonEscape(relGeneric) + "\"}";
    }
    catch (...) { return R"({"ok":false,"error":"invalid_payload"})"; }
}

// ---------- abdmListWorkingDirFiles ----------
inline std::string handleListWorkingDirFiles(std::string_view payload) noexcept
{
    try
    {
        const auto parsed = choc::json::parse(payload);
        if (!parsed.isObject()) return R"({"ok":false,"error":"invalid_payload"})";
        const std::string dir = parsed["dir"].getWithDefault<std::string>("");
        const std::string suffix = parsed["suffix"].getWithDefault<std::string>("");
        if (dir.empty() || dir.find("..") != std::string::npos) return R"({"ok":false,"error":"missing_dir"})";
        std::error_code ec;
        const std::filesystem::path baseDir(dir);
        if (!std::filesystem::is_directory(baseDir, ec)) return R"({"ok":false,"error":"missing_dir"})";
        std::ostringstream os;
        os << "{\"ok\":true,\"files\":[";
        bool first = true;
        for (const auto& entry : std::filesystem::directory_iterator(baseDir, ec))
        {
            if (ec) break;
            if (entry.is_symlink(ec) || !entry.is_regular_file(ec)) continue;
            const auto fileName = entry.path().filename().string();
            if (!suffix.empty() && (fileName.size() < suffix.size() ||
                fileName.compare(fileName.size() - suffix.size(), suffix.size(), suffix) != 0))
                continue;
            if (!first) os << ',';
            first = false;
            os << '\"' << jsonEscape(fileName) << '\"';
        }
        os << "]}";
        return os.str();
    }
    catch (...) { return R"({"ok":false,"error":"invalid_payload"})"; }
}

// ---------- abdmReadWorkingDirFile ----------
inline std::string handleReadWorkingDirFile(std::string_view payload) noexcept
{
    try
    {
        const auto parsed = choc::json::parse(payload);
        if (!parsed.isObject()) return R"({"ok":false,"error":"invalid_payload"})";
        const std::string dir = parsed["dir"].getWithDefault<std::string>("");
        const std::string relative = parsed["path"].getWithDefault<std::string>("");
        if (dir.empty() || relative.empty()) return R"({"ok":false,"error":"missing_path"})";
        std::error_code ec;
        const std::filesystem::path baseDir(dir);
        if (!std::filesystem::is_directory(baseDir, ec)) return R"({"ok":false,"error":"missing_dir"})";
        std::filesystem::path target;
        std::string relGeneric;
        if (!resolveContainedPath(baseDir, relative, target, relGeneric)) return R"({"ok":false,"error":"unsafe_path"})";
        if (!std::filesystem::is_regular_file(target, ec)) return R"({"ok":false,"error":"missing_file"})";
        std::ifstream ifs(target, std::ios::binary);
        if (!ifs) return R"({"ok":false,"error":"missing_file"})";
        std::ostringstream ss;
        ss << ifs.rdbuf();
        return "{\"ok\":true,\"file\":\"" + jsonEscape(relGeneric) + "\",\"text\":\"" + jsonEscape(ss.str()) + "\"}";
    }
    catch (...) { return R"({"ok":false,"error":"invalid_payload"})"; }
}

inline bool handleJuceInvokeMethod(std::string_view name, const choc::value::ValueView& params,
                                   std::string& outResultJson) noexcept
{
    std::string arg0;
    if (params.isArray() && params.size() > 0) arg0 = params[0].getWithDefault<std::string>("");
    else if (params.isString()) arg0 = params.getWithDefault<std::string>("");

    std::string inner;
    if (name == "abdmLoadWorkingDirModules") inner = handleLoadWorkingDirModules(arg0);
    else if (name == "abdmSaveWorkingDirFile") inner = handleSaveWorkingDirFile(arg0);
    else if (name == "abdmListWorkingDirFiles") inner = handleListWorkingDirFiles(arg0);
    else if (name == "abdmReadWorkingDirFile") inner = handleReadWorkingDirFile(arg0);
    else return false;

    outResultJson = "{\"result\":" + inner + "}";
    return true;
}

} // namespace abd::axmod::dry
