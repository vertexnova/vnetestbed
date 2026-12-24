#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Cache options and build presets (VNE_TESTBED_DEV / VNE_TESTBED_CI). Included before the dependencies, which
# depend on the first three options. The OpenGL / OpenGL ES options are in VneTestbedBackend.cmake.
#
# Reads:  _VNETESTBED_IS_TOP_LEVEL
# Sets:   the options listed in cmake/README.md, CMAKE_POSITION_INDEPENDENT_CODE
#
# VNE_TESTBED_* names do not clash with a parent project. ENABLE_* and WARNINGS_AS_ERRORS are shared by every
# VertexNova library in the build: one value applies to the whole tree.

# Static libs linked into shared libs (e.g. libvneinteraction.so on Linux) require PIC on ELF.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# =============================================================================
# Dependency options
# =============================================================================
option(VNE_WITH_VNEINTRACTION "Enable private dependency vneinteraction" ON)
option(VNE_TESTBED_IMGUI "Build ImGui layer (docking + viewports; requires OpenGL + GLFW)" ON)
option(VNE_TESTBED_VNEIO "Enable vneio for logo (ImGui + GLFW window icon); requires nrrdio in vneio deps" ON)

# =============================================================================
# Build options
# =============================================================================
option(VNE_TESTBED_DEV "Dev build: enable tests (local development)" ${_VNETESTBED_IS_TOP_LEVEL})
option(VNE_TESTBED_CI "CI build: enable tests (e.g. -DVNE_TESTBED_CI=ON in pipelines)" OFF)
if(VNE_TESTBED_CI)
    set(VNE_TESTBED_DEV OFF CACHE BOOL "" FORCE)
endif()
option(VNE_TESTBED_TESTS "Build vnetestbed test suite (turn OFF when used as submodule)" ON)
option(VNE_TESTBED_SAMPLES "Build vnetestbed sample programs (samples/; turn OFF when used as submodule)" OFF)
option(ENABLE_DOXYGEN "Enable Doxygen documentation builds" OFF)
option(ENABLE_COVERAGE "Enable code coverage reporting" OFF)
option(ENABLE_ASAN "Enable AddressSanitizer + UndefinedBehaviorSanitizer (Clang/GCC, Linux/macOS only)" OFF)
option(WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

# =============================================================================
# Presets
# =============================================================================
if(VNE_TESTBED_CI)
    set(VNE_TESTBED_TESTS ON CACHE BOOL "" FORCE)
    set(VNE_TESTBED_SAMPLES OFF CACHE BOOL "" FORCE)
    message(STATUS "VneTestbed: CI build -> VNE_TESTBED_TESTS=ON, VNE_TESTBED_SAMPLES=OFF")
elseif(VNE_TESTBED_DEV)
    set(VNE_TESTBED_TESTS ON CACHE BOOL "" FORCE)
    set(VNE_TESTBED_SAMPLES ON CACHE BOOL "" FORCE)
    message(STATUS "VneTestbed: DEV build -> VNE_TESTBED_TESTS=ON, VNE_TESTBED_SAMPLES=ON")
endif()
