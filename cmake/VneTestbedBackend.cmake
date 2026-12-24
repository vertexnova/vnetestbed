#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Graphics backend options. Included after the dependencies: a backend needs both glad and glfw.
# Desktop defaults to OpenGL, iOS / Android / visionOS / Web to OpenGL ES; ES wins when both are on.
#
# Reads:  VNE_TARGET_PLATFORM
# Sets:   VNE_TESTBED_OPENGL, VNE_TESTBED_OPENGLES

if(TARGET glad::glad AND TARGET glfw)
    if(VNE_TARGET_PLATFORM STREQUAL "iOS" OR VNE_TARGET_PLATFORM STREQUAL "Android"
       OR VNE_TARGET_PLATFORM STREQUAL "visionOS" OR VNE_TARGET_PLATFORM STREQUAL "Web")
        set(_vne_testbed_gl_default_es ON)
    else()
        set(_vne_testbed_gl_default_es OFF)
    endif()
    if(_vne_testbed_gl_default_es)
        set(_vne_testbed_gl_default_opengl OFF)
    else()
        set(_vne_testbed_gl_default_opengl ON)
    endif()
    option(VNE_TESTBED_OPENGL "Build the OpenGL 4.1 render adapter, debug draw, and demo layers" ${_vne_testbed_gl_default_opengl})
    option(VNE_TESTBED_OPENGLES "Build OpenGL ES 3.0 backend" ${_vne_testbed_gl_default_es})
else()
    set(VNE_TESTBED_OPENGL OFF CACHE BOOL "Build OpenGL 4.1 backend (requires glad and glfw)" FORCE)
    set(VNE_TESTBED_OPENGLES OFF CACHE BOOL "Build OpenGL ES 3.0 backend (requires glad and glfw)" FORCE)
    if(TARGET glad::glad AND NOT TARGET glfw)
        message(STATUS "VNE_TESTBED_OPENGL/OPENGLES: OFF - GLFW required (glad found, glfw missing)")
    else()
        message(STATUS "VNE_TESTBED_OPENGL / VNE_TESTBED_OPENGLES: OFF - glad or glfw not found")
    endif()
endif()
if(VNE_TESTBED_OPENGLES)
    set(VNE_TESTBED_OPENGL OFF)
endif()
