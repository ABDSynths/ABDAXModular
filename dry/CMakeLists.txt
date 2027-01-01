cmake_minimum_required(VERSION 3.22)
project(ABDModular_Dry VERSION 0.1.0 LANGUAGES C CXX)

if(APPLE AND NOT EMSCRIPTEN)
    if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET OR "${CMAKE_OSX_DEPLOYMENT_TARGET}" STREQUAL "")
        set(CMAKE_OSX_DEPLOYMENT_TARGET "13.3" CACHE STRING "Minimum macOS deployment target" FORCE)
    endif()
    enable_language(OBJC OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(MODULAR_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")

if(NOT EXISTS "${MODULAR_ROOT}/Source/Generated/ModuleSpecs.gen.h")
    find_program(ABD_NODE_EXE node REQUIRED)
    execute_process(
        COMMAND "${ABD_NODE_EXE}" "${MODULAR_ROOT}/scripts/generate_registry.mjs"
        WORKING_DIRECTORY "${MODULAR_ROOT}"
        RESULT_VARIABLE _abdm_gen_rc
    )
    if(NOT _abdm_gen_rc EQUAL 0)
        message(FATAL_ERROR "Failed to generate Source/Generated/ModuleSpecs.gen.h")
    endif()
endif()

# 1. ABDShared (100% JUCE-free PluginWrapper + DspCore)
set(ABDSHARED_BUILD_AUTOUPDATER OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_HARDWAREDRIVERS OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_BANKMANAGER OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_AUDIOCOMPARATOR OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_PLUGINWRAPPER ON CACHE BOOL "" FORCE)

add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../../ABDShared/Code" "${CMAKE_BINARY_DIR}/ABDShared_build")

# 2. Core DSP (100% JUCE-free from DspSources.cmake)
include("${MODULAR_ROOT}/DspSources.cmake")

set(ABDM_DRY_SHARED_SRCS)
foreach(s IN LISTS ABDM_SHARED_DSP_SOURCES)
    if(IS_ABSOLUTE "${s}")
        list(APPEND ABDM_DRY_SHARED_SRCS "${s}")
    else()
        list(APPEND ABDM_DRY_SHARED_SRCS "${MODULAR_ROOT}/${s}")
    endif()
endforeach()

set(ABDM_DRY_CORE_SRCS)
foreach(s IN LISTS ABDM_CORE_DSP_SOURCES)
    if(IS_ABSOLUTE "${s}")
        list(APPEND ABDM_DRY_CORE_SRCS "${s}")
    else()
        list(APPEND ABDM_DRY_CORE_SRCS "${MODULAR_ROOT}/${s}")
    endif()
endforeach()

if(NOT TARGET ABDAXModular_SharedDsp)
    add_library(ABDAXModular_SharedDsp STATIC ${ABDM_DRY_SHARED_SRCS})
    target_include_directories(ABDAXModular_SharedDsp SYSTEM PUBLIC ${ABDM_SHARED_INCLUDE_DIRS})
endif()

if(NOT TARGET ABDAXModular_Core)
    add_library(ABDAXModular_Core STATIC ${ABDM_DRY_CORE_SRCS})
    target_include_directories(ABDAXModular_Core PUBLIC ${ABDM_CORE_INCLUDE_DIRS})
    target_include_directories(ABDAXModular_Core SYSTEM PUBLIC ${ABDM_SHARED_INCLUDE_DIRS})
    target_link_libraries(ABDAXModular_Core PUBLIC ABDAXModular_SharedDsp)
endif()

# 3. Engine library + Plugin targets (CLAP, VST3, VST2, Standalone)
add_library(abdmodular_engine STATIC
    "${CMAKE_CURRENT_LIST_DIR}/ModularPluginAdapter.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ModularPluginBridge.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ModularPluginEngineBridge.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ModularPluginParams.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ModularPluginState.cpp"
)

target_include_directories(abdmodular_engine PUBLIC
    "${MODULAR_ROOT}/Source"
    "${MODULAR_ROOT}/../ABDShared/Code"
)

target_link_libraries(abdmodular_engine PUBLIC
    ABDShared::PluginWrapper
    ABDAXModular_Core
)

abd_add_synth_plugin(
    TARGET ABDModular
    OUTPUT_NAME "ABDModular"
    ENGINE_LIB abdmodular_engine
    WEBUI_DIST_DIR "${MODULAR_ROOT}/WebUI/dist"
    WEBUI_SOURCE_DIR "${MODULAR_ROOT}/WebUI"
    BUNDLE_IDENTIFIER "com.abdsynths.abdmodular"
    BUNDLE_VERSION "0.1.0"
    VST3_TUID "414244534D4F44550000000000000008"
    AU_MANUFACTURER_NAME "ABD Synths"
    AU_MANUFACTURER_CODE "ABDS"
    AU_SUBTYPE_CODE "MODU"
)

if(WIN32 AND TARGET ABDModular_Standalone AND EXISTS "${MODULAR_ROOT}/Assets/icons/abdmodular.rc")
    target_sources(ABDModular_Standalone PRIVATE "${MODULAR_ROOT}/Assets/icons/abdmodular.rc")
endif()
