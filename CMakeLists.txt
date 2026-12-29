# ==============================================================================
# OpenXML-CPP - Modern C++23 OpenXML Engine
# ==============================================================================
# 版本: 0.4.2
# 标准: C++23
# 许可证: Dual License (GNU AGPL v3.0 / Commercial License)
# ==============================================================================

cmake_minimum_required(VERSION 3.25)

option(OPENXML_BUILD_TESTS "Build kernel, ABI, and conformance tests" ON)
option(OPENXML_SINGLE_BOUNDARY "Build the isolated C ABI kernel (always enabled)" ON)
option(OPENXML_COMPILER_CACHE "Use an installed sccache or ccache compiler launcher" OFF)

if(NOT OPENXML_SINGLE_BOUNDARY)
    message(FATAL_ERROR "OpenXML-CPP only supports the single-boundary engine (OPENXML_SINGLE_BOUNDARY=ON).")
endif()

# Optional machine-local vcpkg override (git-ignored via *.cmake)
include("${CMAKE_CURRENT_SOURCE_DIR}/.vcpkg-local.cmake" OPTIONAL)

project(OpenXML-CPP
    VERSION 0.4.2
    DESCRIPTION "Native C++23 engine for OpenXML document creation, editing, and validation"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(OPENXML_COMPILER_CACHE AND NOT CMAKE_CXX_COMPILER_LAUNCHER)
    find_program(OPENXML_CACHE_PROGRAM NAMES sccache ccache REQUIRED)
    set(CMAKE_CXX_COMPILER_LAUNCHER "${OPENXML_CACHE_PROGRAM}")
endif()

include(CMakeDependentOption)
cmake_dependent_option(OPENXML_BUILD_SHARED "Build a single C shared library" ON "NOT EMSCRIPTEN" OFF)

if(OPENXML_BUILD_TESTS)
    enable_testing()
endif()

add_subdirectory(engine)
