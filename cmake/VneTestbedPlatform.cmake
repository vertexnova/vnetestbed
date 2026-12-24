#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Target platform name, shared with the other VertexNova libraries, and its compile definition. A parent project
# that already set VNE_TARGET_PLATFORM keeps its value. Included before the dependencies, which also get the
# definition.
#
# Sets:   VNE_TARGET_PLATFORM      Web, Windows, visionOS, iOS, macOS, Android or Linux
#         VNE_PLATFORM_DEFINITION  e.g. VNE_PLATFORM_LINUX

if(NOT DEFINED VNE_TARGET_PLATFORM)
    if(EMSCRIPTEN)
        set(VNE_TARGET_PLATFORM "Web")
    elseif(WIN32)
        set(VNE_TARGET_PLATFORM "Windows")
    elseif(APPLE AND (VISIONOS OR CMAKE_SYSTEM_NAME STREQUAL "visionOS"))
        set(VNE_TARGET_PLATFORM "visionOS")
    elseif(APPLE AND (IOS OR CMAKE_SYSTEM_NAME STREQUAL "iOS"))
        set(VNE_TARGET_PLATFORM "iOS")
    elseif(APPLE)
        set(VNE_TARGET_PLATFORM "macOS")
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" OR CMAKE_SYSTEM_NAME STREQUAL "Android")
        set(VNE_TARGET_PLATFORM "${CMAKE_SYSTEM_NAME}")
    else()
        message(FATAL_ERROR "Unsupported platform: ${CMAKE_SYSTEM_NAME}")
    endif()
endif()
message(STATUS "VneTestbed: platform ${VNE_TARGET_PLATFORM}")

set(VNE_PLATFORM_DEFINITION "")
if(VNE_TARGET_PLATFORM STREQUAL "Windows")
    set(VNE_PLATFORM_DEFINITION VNE_PLATFORM_WIN)
elseif(VNE_TARGET_PLATFORM MATCHES "^(macOS|iOS|visionOS|Linux|Android|Web)$")
    string(TOUPPER "VNE_PLATFORM_${VNE_TARGET_PLATFORM}" VNE_PLATFORM_DEFINITION)
endif()
if(VNE_PLATFORM_DEFINITION)
    add_compile_definitions(${VNE_PLATFORM_DEFINITION})
endif()
