#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Dependencies. Each one is taken from the parent project when it already defines the target.
#   vnecommon, vnelogging            deps/internal
#   glfw                             deps/external
#   glad                             deps/internal
#   Dear ImGui                       deps/external (VNE_TESTBED_IMGUI, see VneTestbedImgui.cmake)
#   vneevents, vnemath, vnescene     deps/internal
#   vneio                            deps/internal (VNE_TESTBED_VNEIO; needs ImGui and nrrdio)
#   vneinteraction                   deps/internal (VNE_WITH_VNEINTRACTION, required when ON)
#
# Reads:  VNE_DEPS_INTERNAL_DIR, VNE_DEPS_EXTERNAL_DIR and the options above
# Sets:   VNE_TESTBED_IMGUI_AVAILABLE, VNE_TESTBED_HAVE_VNEIO

include(VneUseDep)

# Variables set here are scoped to the function, so the subprojects' options see them (CMP0077).
# vnemath writes BUILD_TESTS / BUILD_EXAMPLES back into the cache, so the function puts both cache entries back.
function(_vnetestbed_add_internal_deps)
    foreach(_var IN ITEMS BUILD_TESTS BUILD_EXAMPLES)
        if(DEFINED CACHE{${_var}})
            set(_cached_${_var} "$CACHE{${_var}}")
        endif()
    endforeach()
    set(BUILD_TESTS OFF)
    set(BUILD_EXAMPLES OFF)
    set(GLFW_BUILD_TESTS OFF)
    set(GLFW_BUILD_EXAMPLES OFF)
    set(GLFW_BUILD_DOCS OFF)
    set(VNE_MATH_TESTS OFF)
    set(VNE_SCENE_TESTS OFF)
    set(VNEIO_BUILD_TESTS OFF)
    set(VNEIO_BUILD_EXAMPLES OFF)
    set(VNE_INTERACTION_DEV OFF)
    set(VNE_INTERACTION_CI OFF)
    set(VNE_INTERACTION_TESTS OFF)
    set(VNE_INTERACTION_EXAMPLES OFF)

    vne_use_dep(TARGET vne::common SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vnecommon"
        BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vnecommon")
    vne_use_dep(TARGET vne::logging SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vnelogging"
        BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vnelogging")
    vne_use_dep(TARGET glfw SUBDIR "${VNE_DEPS_EXTERNAL_DIR}/glfw"
        BINARY_DIR "${CMAKE_BINARY_DIR}/deps/external/glfw")
    vne_use_dep(TARGET glad::glad SUBDIR "${VNE_DEPS_INTERNAL_DIR}/glad"
        BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/glad")

    set(VNE_TESTBED_IMGUI_AVAILABLE OFF)
    if(VNE_TESTBED_IMGUI AND TARGET glfw AND TARGET glad::glad)
        if(EXISTS "${VNE_DEPS_EXTERNAL_DIR}/imgui/imgui.h")
            include(VneTestbedImgui)
            set(VNE_TESTBED_IMGUI_AVAILABLE ON)
            message(STATUS "VNE_TESTBED_IMGUI: available (imgui submodule found)")
        else()
            message(STATUS "VNE_TESTBED_IMGUI: OFF - imgui submodule not initialized")
            message(STATUS "  Run: git submodule update --init deps/external/imgui")
        endif()
    elseif(VNE_TESTBED_IMGUI)
        message(STATUS "VNE_TESTBED_IMGUI: OFF - requires glfw and glad")
    endif()

    vne_use_dep(TARGET vne::events SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vneevents"
        BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vneevents")
    vne_use_dep(TARGET vne::math SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vnemath"
        BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vnemath")
    vne_use_dep(TARGET vne::scene SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vnescene"
        BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vnescene")

    # vneio loads the logo (ImGui + GLFW window icon). Its image component requires nrrdio.
    set(VNE_TESTBED_HAVE_VNEIO OFF)
    set(_vneio_dir "${VNE_DEPS_INTERNAL_DIR}/vneio")
    if(VNE_TESTBED_IMGUI_AVAILABLE AND VNE_TESTBED_VNEIO AND EXISTS "${_vneio_dir}/CMakeLists.txt")
        find_package(nrrdio QUIET)
        if(nrrdio_FOUND
           OR EXISTS "${_vneio_dir}/deps/external/nrrdio/CMakeLists.txt"
           OR EXISTS "${_vneio_dir}/deps/external/nrrdio/nrrdio/CMakeLists.txt")
            vne_use_dep(TARGET vne::io SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vneio"
                BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vneio")
            if(TARGET vne::io)
                set(VNE_TESTBED_HAVE_VNEIO ON)
                message(STATUS "VneTestbed: vneio linked, logo in ImGui + GLFW window icon")
                # Static vneio includes the shared vnelogging headers. vneio disables MSVC C4251 only when
                # its own libraries are shared, so WARNINGS_AS_ERRORS turns those DLL-interface warnings into
                # errors (C2220) while compiling vneio_image and vneio_mesh. The flag is copied from
                # VneIoWarnings onto each component.
                if(MSVC AND TARGET VneIoWarnings)
                    target_compile_options(VneIoWarnings INTERFACE /wd4251 /wd4275)
                endif()
            endif()
        else()
            message(STATUS "VneTestbed: vneio skipped (nrrdio required: add deps/external/nrrdio under vneio)")
        endif()
    endif()

    if(VNE_WITH_VNEINTRACTION)
        if(NOT EXISTS "${VNE_DEPS_INTERNAL_DIR}/vneinteraction/CMakeLists.txt")
            message(FATAL_ERROR
                "VNE_WITH_VNEINTRACTION=ON but submodule 'deps/internal/vneinteraction' is missing.\n"
                "Run: git submodule update --init deps/internal/vneinteraction\n"
                "Or disable: -DVNE_WITH_VNEINTRACTION=OFF")
        endif()
        vne_use_dep(TARGET vne::interaction SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vneinteraction"
            BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vneinteraction")
        message(STATUS "vneinteraction enabled (from submodule).")
    else()
        message(STATUS "vneinteraction disabled. Building without private dependency.")
    endif()

    foreach(_var IN ITEMS BUILD_TESTS BUILD_EXAMPLES)
        if(DEFINED _cached_${_var})
            set(${_var} "${_cached_${_var}}" CACHE BOOL "" FORCE)
        else()
            unset(${_var} CACHE)
        endif()
    endforeach()
    set(VNE_TESTBED_IMGUI_AVAILABLE ${VNE_TESTBED_IMGUI_AVAILABLE} PARENT_SCOPE)
    set(VNE_TESTBED_HAVE_VNEIO ${VNE_TESTBED_HAVE_VNEIO} PARENT_SCOPE)
endfunction()
_vnetestbed_add_internal_deps()
