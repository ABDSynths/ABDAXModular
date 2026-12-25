#include "Modules/Wave6Modules.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace abd::axmod::dsp {

// ---- expr_audio: compilacion en el hilo de control, evaluacion sin heap en process ----

namespace {

constexpr int kExprStack = 32;

// Puntero al primer caracter no blanco; sirve para exigir que no sobre texto.
const char* skipTrailing(const char* s) noexcept
{
    if (s == nullptr) return nullptr;
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') ++s;
    return s;
}

} // namespace

void ExprAudioModule::prepare(double, std::uint32_t) noexcept { reset(); }

void ExprAudioModule::reset() noexcept { active_.store(nullptr, std::memory_order_release); }

void ExprAudioModule::setParam(spec::ParamId, float) noexcept {}

void ExprAudioModule::setTextParam(spec::TextParamId param, const char* text) noexcept
{
    if (param != spec::TextParamId::expr_audio_formula) return;
    compile(text);
}

void ExprAudioModule::compile(const char* text) noexcept
{
    struct Parser
    {
        const char* p{nullptr};
        Program* prog{nullptr};
        bool ok{true};

        void skip() noexcept { while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') ++p; }
        void emit(Op op) noexcept
        {
            if (prog->size >= prog->ops.size()) { ok = false; return; }
            prog->ops[prog->size] = op;
            prog->values[prog->size] = 0.0f;
            ++prog->size;
        }
        void emitConst(float value) noexcept
        {
            emit(Op::constant);
            if (ok) prog->values[prog->size - 1] = value;
        }
        void expression() noexcept
        {
            term();
            for (;;)
            {
                skip();
                if (*p == '+') { ++p; term(); emit(Op::add); }
                else if (*p == '-') { ++p; term(); emit(Op::sub); }
                else return;
            }
        }
        void term() noexcept
        {
            factor();
            for (;;)
            {
                skip();
                if (*p == '*') { ++p; factor(); emit(Op::mul); }
                else if (*p == '/') { ++p; factor(); emit(Op::div); }
                else return;
            }
        }
        void factor() noexcept
        {
            skip();
            if (*p == '+') { ++p; factor(); return; }
            if (*p == '-') { ++p; factor(); emit(Op::neg); return; }
            primary();
        }
        void number() noexcept
        {
            float value = 0.0f;
            bool any = false;
            while (*p >= '0' && *p <= '9') { value = value * 10.0f + static_cast<float>(*p - '0'); ++p; any = true; }
            if (*p == '.')
            {
                ++p;
                float scale = 0.1f;
                while (*p >= '0' && *p <= '9') { value += static_cast<float>(*p - '0') * scale; scale *= 0.1f; ++p; any = true; }
            }
            if (!any) { ok = false; return; }
            emitConst(value);
        }
        void primary() noexcept
        {
            skip();
            if (*p == '(') { ++p; expression(); skip(); if (*p == ')') ++p; else ok = false; return; }
            if (*p == '$')
            {
                // $v1/$x1 es la entrada 1 y $v2/$x2 la entrada 2.
                ++p;
                if (*p == 'v' || *p == 'V' || *p == 'x' || *p == 'X') ++p;
                emit(*p == '2' ? Op::input2 : Op::input);
                if (*p == '1' || *p == '2') ++p;
                return;
            }
            if ((*p >= '0' && *p <= '9') || *p == '.') { number(); return; }
            if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z'))
            {
                char name[8] = {};
                int len = 0;
                while (((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_') && len < 7)
                    name[len++] = static_cast<char>((*p >= 'A' && *p <= 'Z') ? (*p - 'A' + 'a') : *p), ++p;
                skip();
                if (*p == '(')
                {
                    ++p; expression(); skip(); if (*p == ')') ++p; else { ok = false; return; }
                    if (len == 3 && name[0] == 's' && name[1] == 'i' && name[2] == 'n') emit(Op::sin);
                    else if (len == 3 && name[0] == 'c' && name[1] == 'o' && name[2] == 's') emit(Op::cos);
                    else if (len == 3 && name[0] == 't' && name[1] == 'a' && name[2] == 'n') emit(Op::tan);
                    else if (len == 4 && name[0] == 't' && name[1] == 'a' && name[2] == 'n' && name[3] == 'h') emit(Op::tanh);
                    else if (len == 3 && name[0] == 'a' && name[1] == 'b' && name[2] == 's') emit(Op::abs);
                    else if (len == 3 && name[0] == 'e' && name[1] == 'x' && name[2] == 'p') emit(Op::exp);
                    else if (len == 3 && name[0] == 'l' && name[1] == 'o' && name[2] == 'g') emit(Op::log);
                    else if (len == 4 && name[0] == 's' && name[1] == 'q' && name[2] == 'r' && name[3] == 't') emit(Op::sqrt);
                    else if (len == 5 && name[0] == 'f' && name[1] == 'l' && name[2] == 'o' && name[3] == 'o' && name[4] == 'r') emit(Op::floor);
                    else ok = false;
                    return;
                }
                if (len == 2 && name[0] == 'p' && name[1] == 'i') { emitConst(3.14159265f); return; }
                if (len == 1 && name[0] == 'e') { emitConst(2.71828183f); return; }
                if (len == 1 && name[0] == 'x') { emit(Op::input); return; }
                if (len == 2 && name[0] == 'v' && name[1] == '1') { emit(Op::input); return; }
                if (len == 2 && name[0] == 'v' && name[1] == '2') { emit(Op::input2); return; }
                if (len == 2 && name[0] == 'x' && name[1] == '2') { emit(Op::input2); return; }
                if (len == 2 && name[0] == 'i' && name[1] == 'n') { emit(Op::input); return; }
                if (len == 3 && name[0] == 'i' && name[1] == 'n' && name[2] == '2') { emit(Op::input2); return; }
                ok = false;
                return;
            }
            ok = false;
        }
    };

    if (text == nullptr) text = "";
    // Hueco libre: ni es el publicado ni lo tiene un lector. Con 4 huecos y un solo
    // lector siempre hay dos candidatos, asi que este bucle elige en la primera vuelta.
    const Program* current = active_.load(std::memory_order_seq_cst);
    std::size_t slot = kSlots;
    for (std::size_t i = 0; i < kSlots && slot == kSlots; ++i)
    {
        const std::size_t candidate = (publishSlot_ + 1 + i) % kSlots;
        if (&programs_[candidate] == current) continue;
        if (readers_[candidate].load(std::memory_order_seq_cst) == 0) slot = candidate;
    }
    if (slot == kSlots) return; // sin hueco libre en este instante: se mantiene el anterior
    publishSlot_ = slot;

    Program& prog = programs_[slot];
    prog.size = 0;
    prog.valid = false;
    Parser parser{text, &prog};
    parser.expression();
    parser.skip();
    const char* rest = skipTrailing(parser.p);
    prog.valid = parser.ok && rest != nullptr && *rest == '\0' && prog.size > 0;
    active_.store(prog.valid ? &prog : nullptr, std::memory_order_seq_cst);
}

void ExprAudioModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    // Se marca el hueco antes de confirmar que sigue publicado: el control no lo pisa
    // mientras el contador sea mayor que cero. Con un tope de kAcquireTries intentos el
    // hilo de audio no puede girar sin fin si el control publica muy seguido; si se
    // agotan, prog queda nulo y la salida copia la entrada.
    const Program* prog = nullptr;
    std::size_t progSlot = kSlots;
    for (int attempt = 0; attempt < kAcquireTries; ++attempt)
    {
        const Program* candidate = active_.load(std::memory_order_seq_cst);
        if (candidate == nullptr) break;
        const auto index = static_cast<std::size_t>(candidate - programs_.data());
        readers_[index].fetch_add(1, std::memory_order_seq_cst);
        if (active_.load(std::memory_order_seq_cst) == candidate) { prog = candidate; progSlot = index; break; }
        readers_[index].fetch_sub(1, std::memory_order_seq_cst);
    }
    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float x = inputs ? PortBus::sanitizeSample(inputs[0].data[0][i]) : 0.0f;
        const float x2 = inputs ? PortBus::sanitizeSample(inputs[1].data[0][i]) : 0.0f;
        float y = x;
        if (prog != nullptr && prog->valid && prog->size > 0)
        {
            float stack[kExprStack];
            int sp = 0;
            bool good = true;
            for (std::uint16_t k = 0; k < prog->size && good; ++k)
            {
                const Op op = prog->ops[k];
                if (op == Op::constant) { if (sp >= kExprStack) { good = false; break; } stack[sp++] = prog->values[k]; continue; }
                if (op == Op::input) { if (sp >= kExprStack) { good = false; break; } stack[sp++] = x; continue; }
                if (op == Op::input2) { if (sp >= kExprStack) { good = false; break; } stack[sp++] = x2; continue; }
                if (op == Op::neg) { if (sp < 1) { good = false; break; } stack[sp - 1] = -stack[sp - 1]; continue; }
                if (op == Op::add || op == Op::sub || op == Op::mul || op == Op::div)
                {
                    if (sp < 2) { good = false; break; }
                    const float b = stack[--sp];
                    float& lhs = stack[sp - 1];
                    if (op == Op::add) lhs += b;
                    else if (op == Op::sub) lhs -= b;
                    else if (op == Op::mul) lhs *= b;
                    else lhs = std::fabs(b) < 1.0e-12f ? 0.0f : lhs / b;
                    continue;
                }
                if (sp < 1) { good = false; break; }
                float& a = stack[sp - 1];
                switch (op)
                {
                    case Op::sin: a = std::sin(a); break;
                    case Op::cos: a = std::cos(a); break;
                    case Op::tan: a = std::tan(a); break;
                    case Op::tanh: a = std::tanh(a); break;
                    case Op::abs: a = std::fabs(a); break;
                    case Op::exp: a = std::exp(std::min(a, 20.0f)); break;
                    case Op::log: a = a > 0.0f ? std::log(a) : 0.0f; break;
                    case Op::sqrt: a = a > 0.0f ? std::sqrt(a) : 0.0f; break;
                    case Op::floor: a = std::floor(a); break;
                    default: good = false; break;
                }
            }
            y = (good && sp == 1) ? stack[0] : 0.0f;
        }
        outputs[0].data[0][i] = std::isfinite(y) ? std::clamp(y, -8.0f, 8.0f) : 0.0f;
    }
    if (progSlot < kSlots) readers_[progSlot].fetch_sub(1, std::memory_order_seq_cst);
}

} // namespace abd::axmod::dsp
