#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   February 2026
#
# Autodoc:   yes
#==============================================================================

# vnetestbed - application, layers, OpenGL / ImGui backend and samples for trying VertexNova libraries.
#
# This file only sets the project up and includes the cmake/ modules in order; cmake/README.md describes each
# module and every cache option.
#    1. Project, version, paths
#    2. cmake/VneTestbedOptions.cmake          options, DEV / CI presets
#    3. cmake/VneTestbedPlatform.cmake         VNE_TARGET_PLATFORM and VNE_PLATFORM_* definitions
#    4. cmake/VneTestbedDeps.cmake             VertexNova libraries, glfw, glad, ImGui
#    5. cmake/VneTestbedBackend.cmake          OpenGL / OpenGL ES options
#    6. cmake/VneTestbedInstrumentation.cmake  coverage, sanitizers, TestbedSanitizers
#    7. cmake/VneTestbedTargetHelpers.cmake    warnings and build settings interfaces
#    8. cmake/VneTestbedLogo.cmake             logo PNG and macOS icon
#    9. src/, tests/, samples/
#   10. cmake/VneTestbedDocs.cmake             vnetestbed_doc_doxygen
#   11. cmake/VneTestbedInstall.cmake          install rules

cmake_minimum_required(VERSION 3.19)

# Single source of truth for the version (updated by release-please on release).
file(READ "${CMAKE_CURRENT_LIST_DIR}/VERSION" _vnetestbed_version)
string(STRIP "${_vnetestbed_version}" _vnetestbed_version)
project(vnetestbed VERSION ${_vnetestbed_version} LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    set(_VNETESTBED_IS_TOP_LEVEL TRUE)
else()
    set(_VNETESTBED_IS_TOP_LEVEL FALSE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# =============================================================================
# Paths and CMake module path
# =============================================================================
set(VNE_DEPS_INTERNAL_DIR ${PROJECT_SOURCE_DIR}/deps/internal)
set(VNE_DEPS_EXTERNAL_DIR ${PROJECT_SOURCE_DIR}/deps/external)
set(VNE_INCLUDE_DIR ${PROJECT_SOURCE_DIR}/include)
set(VNE_SRC_DIR ${PROJECT_SOURCE_DIR}/src)

if(NOT EXISTS "${PROJECT_SOURCE_DIR}/cmake/vnecmake/modules/VneUseDep.cmake")
    message(FATAL_ERROR "vnecmake not found at cmake/vnecmake. Run: git submodule update --init --recursive")
endif()
list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake/vnecmake/modules" "${PROJECT_SOURCE_DIR}/cmake")

include(ProjectSetup)

# =============================================================================
# Options, platform, dependencies, compile helpers
# =============================================================================
include(VneTestbedOptions)
include(VneTestbedPlatform)
include(VneTestbedDeps)
include(VneTestbedBackend)
include(VneTestbedInstrumentation)
include(VneTestbedTargetHelpers)
include(VneTestbedLogo)

configure_file(${PROJECT_SOURCE_DIR}/configs/config.h.in ${CMAKE_BINARY_DIR}/config.h)
include_directories(${CMAKE_BINARY_DIR})

# =============================================================================
# Library, tests, samples
# =============================================================================
add_subdirectory(src)

if(VNE_TESTBED_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
if(VNE_TESTBED_SAMPLES)
    add_subdirectory(samples)
endif()

# =============================================================================
# Documentation and install
# =============================================================================
include(VneTestbedDocs)
include(VneTestbedInstall)
