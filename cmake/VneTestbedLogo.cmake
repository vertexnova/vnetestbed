#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Logo images generated from icons/vertexnova_logo_medallion_only.svg with rsvg-convert.
#
# Reads:  VNE_TESTBED_HAVE_VNEIO, VNE_TESTBED_IMGUI_AVAILABLE
# Sets:   VNETESTBED_LOGO_PNG_PATH     logo for ImGui and the GLFW window icon, or "" (config.h.in adds the quotes)
#         VNETESTBED_MACOS_ICON_ICNS   app bundle icon for the Dock and menu, or "" (macOS only, where
#                                      glfwSetWindowIcon does not work)

set(VNETESTBED_LOGO_PNG_PATH "")
set(VNETESTBED_MACOS_ICON_ICNS "")
set(_logo_svg "${PROJECT_SOURCE_DIR}/icons/vertexnova_logo_medallion_only.svg")
if(NOT EXISTS "${_logo_svg}")
    return()
endif()
find_program(RSVG_CONVERT rsvg-convert)

# PNG: generated into the build tree, else the committed icons/*.png when there is one.
if(VNE_TESTBED_HAVE_VNEIO)
    set(_logo_png_build "${CMAKE_BINARY_DIR}/bin/icons/vertexnova_logo_medallion_only.png")
    set(_logo_png_src "${PROJECT_SOURCE_DIR}/icons/vertexnova_logo_medallion_only.png")
    if(RSVG_CONVERT)
        file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/bin/icons")
        execute_process(COMMAND ${RSVG_CONVERT} -w 128 -h 128 -o "${_logo_png_build}" "${_logo_svg}"
            RESULT_VARIABLE _rsvg_ret)
        if(_rsvg_ret EQUAL 0)
            set(VNETESTBED_LOGO_PNG_PATH "${_logo_png_build}")
            message(STATUS "VneTestbed: logo PNG generated at ${VNETESTBED_LOGO_PNG_PATH}")
        endif()
    endif()
    if(NOT VNETESTBED_LOGO_PNG_PATH AND EXISTS "${_logo_png_src}")
        set(VNETESTBED_LOGO_PNG_PATH "${_logo_png_src}")
        message(STATUS "VneTestbed: using logo PNG from source icons/")
    endif()
endif()

# macOS .icns
if(APPLE AND VNE_TESTBED_IMGUI_AVAILABLE AND RSVG_CONVERT)
    set(_iconset_dir "${CMAKE_BINARY_DIR}/icons/vertexnova_logo.iconset")
    set(_icns "${CMAKE_BINARY_DIR}/icons/vertexnova_logo.icns")
    file(MAKE_DIRECTORY "${_iconset_dir}")
    foreach(_size IN ITEMS 16 32 128 256 512)
        execute_process(COMMAND ${RSVG_CONVERT} -w ${_size} -h ${_size}
            -o "${_iconset_dir}/icon_${_size}x${_size}.png" "${_logo_svg}"
            RESULT_VARIABLE _ret)
        if(NOT _ret EQUAL 0)
            return()
        endif()
    endforeach()
    execute_process(COMMAND iconutil -c icns "${_iconset_dir}" -o "${_icns}" RESULT_VARIABLE _ret)
    if(_ret EQUAL 0)
        set(VNETESTBED_MACOS_ICON_ICNS "${_icns}")
        message(STATUS "VneTestbed: macOS app icon generated at ${VNETESTBED_MACOS_ICON_ICNS}")
    endif()
endif()
