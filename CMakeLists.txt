cmake_minimum_required(VERSION 3.22)

if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()

project(ABDAXModular VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(CTest)
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Source/Generated/ModuleSpecs.gen.h")
    find_program(ABD_NODE_EXE node REQUIRED)
    execute_process(
        COMMAND "${ABD_NODE_EXE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_registry.mjs"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        RESULT_VARIABLE _abdm_gen_rc
    )
    if(NOT _abdm_gen_rc EQUAL 0)
        message(FATAL_ERROR "Failed to generate Source/Generated/ModuleSpecs.gen.h")
    endif()
endif()
include("${CMAKE_CURRENT_SOURCE_DIR}/DspSources.cmake")

add_library(ABDAXModular_SharedDsp STATIC ${ABDM_SHARED_DSP_SOURCES})
target_include_directories(ABDAXModular_SharedDsp SYSTEM PUBLIC ${ABDM_SHARED_INCLUDE_DIRS})
if(MSVC)
    target_compile_options(ABDAXModular_SharedDsp PRIVATE /W3 /permissive- /Zc:__cplusplus /Zc:inline)
endif()

add_library(ABDAXModular_Core STATIC ${ABDM_CORE_DSP_SOURCES})
if(MSVC)
    set_source_files_properties(${ABDM_VENDOR_PLAITS_SOURCES} PROPERTIES COMPILE_OPTIONS "/W0")
else()
    set_source_files_properties(${ABDM_VENDOR_PLAITS_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")
endif()
target_include_directories(ABDAXModular_Core PUBLIC ${ABDM_CORE_INCLUDE_DIRS})
target_include_directories(ABDAXModular_Core SYSTEM PUBLIC ${ABDM_SHARED_INCLUDE_DIRS})
target_link_libraries(ABDAXModular_Core PUBLIC ABDAXModular_SharedDsp)

if(MSVC)
    target_compile_options(ABDAXModular_Core PRIVATE /W4 /WX /permissive- /Zc:__cplusplus /Zc:inline)
else()
    target_compile_options(ABDAXModular_Core PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

if(BUILD_TESTING)
    add_executable(ABDAXModular_Tests Tests/AbdmPhase1Tests.cpp)
    target_link_libraries(ABDAXModular_Tests PRIVATE ABDAXModular_Core)
    if(MSVC)
        target_compile_options(ABDAXModular_Tests PRIVATE /W4 /WX /permissive- /Zc:__cplusplus /Zc:inline)
    else()
        target_compile_options(ABDAXModular_Tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
    add_test(NAME ABDAXModular_Core_Tests COMMAND ABDAXModular_Tests)

    add_executable(ABDAXModular_Benchmarks Tests/AbdmBenchmarks.cpp)
    target_link_libraries(ABDAXModular_Benchmarks PRIVATE ABDAXModular_Core)
    if(MSVC)
        target_compile_options(ABDAXModular_Benchmarks PRIVATE /W4 /WX /permissive- /Zc:__cplusplus /Zc:inline)
    else()
        target_compile_options(ABDAXModular_Benchmarks PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
    add_test(NAME ABDAXModular_ZeroAlloc_Benchmark COMMAND ABDAXModular_Benchmarks)
endif()

# ============================================================
# Plugin nativo (CLAP + VST3 + VST2 + AUv2 + Standalone)
# vía ABDShared::PluginWrapper (0 % JUCE, ADR-010)
# La definición del target vive en dry/CMakeLists.txt.
# ============================================================
include("${CMAKE_CURRENT_LIST_DIR}/dry/CMakeLists.txt")

add_executable(ABDAXModular_DrySmoke
    "${CMAKE_CURRENT_LIST_DIR}/Tests/ABDAXModular_DrySmoke.cpp"
)
target_link_libraries(ABDAXModular_DrySmoke PRIVATE abdmodular_engine ABDShared::Testing)
enable_testing()
add_test(NAME ABDAXModular_DrySmoke COMMAND ABDAXModular_DrySmoke)
