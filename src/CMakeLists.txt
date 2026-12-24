#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   February 2026
#
# Autodoc:   yes
#==============================================================================

# Headers are listed next to their sources, so IDEs show them. Headers are not compiled. The graphics backend
# options come from cmake/VneTestbedBackend.cmake.
set(_vnetestbed_inc "${VNE_INCLUDE_DIR}/vertexnova/testbed")

# Application, layers and interfaces
set(_vnetestbed_files
    ${_vnetestbed_inc}/app/application.h
    vertexnova/testbed/app/application.cpp
    ${_vnetestbed_inc}/app/application_descriptor.h
    ${_vnetestbed_inc}/app/demo_application.h
    vertexnova/testbed/app/demo_application.cpp
    ${_vnetestbed_inc}/app/demo_factory.h
    ${_vnetestbed_inc}/app_context.h
    ${_vnetestbed_inc}/layer.h
    vertexnova/testbed/layer.cpp
    ${_vnetestbed_inc}/layer_stack.h
    vertexnova/testbed/layer_stack.cpp
    ${_vnetestbed_inc}/logging_guard.h
    vertexnova/testbed/logging_guard.cpp
    ${_vnetestbed_inc}/render_context.h
    ${_vnetestbed_inc}/render_adapter.h
    ${_vnetestbed_inc}/render_device.h
    ${_vnetestbed_inc}/debug_draw.h
    ${_vnetestbed_inc}/window.h
    ${_vnetestbed_inc}/renderer/irenderer.h
    ${_vnetestbed_inc}/utils/mesh_layer.h
    vertexnova/testbed/utils/mesh_layer.cpp
)

if(TARGET vne::events)
    list(APPEND _vnetestbed_files
        ${_vnetestbed_inc}/app/application_event_listener.h
        vertexnova/testbed/app/application_event_listener.cpp
    )
endif()

# window/ (GLFW window and key mapping), gl/ (RAII OpenGL primitives) and renderer/; glad and glfw required
if(VNE_TESTBED_OPENGL OR VNE_TESTBED_OPENGLES)
    list(APPEND _vnetestbed_files
        ${_vnetestbed_inc}/window/double_click_detector.h
        ${_vnetestbed_inc}/window/glfw_window_descriptor.h
        ${_vnetestbed_inc}/window/glfw_key_mapping.h
        vertexnova/testbed/window/glfw_key_mapping.cpp
        ${_vnetestbed_inc}/window/glfw_window.h
        vertexnova/testbed/window/glfw_window.cpp
        ${_vnetestbed_inc}/gl/buffer_layout.h
        ${_vnetestbed_inc}/gl/shader.h
        vertexnova/testbed/gl/shader.cpp
        ${_vnetestbed_inc}/gl/vertex_buffer.h
        vertexnova/testbed/gl/vertex_buffer.cpp
        ${_vnetestbed_inc}/gl/vertex_array.h
        vertexnova/testbed/gl/vertex_array.cpp
        ${_vnetestbed_inc}/gl/index_buffer.h
        vertexnova/testbed/gl/index_buffer.cpp
        ${_vnetestbed_inc}/gl/opengl_context.h
        vertexnova/testbed/gl/opengl_context.cpp
        ${_vnetestbed_inc}/gl/texture2d.h
        vertexnova/testbed/gl/texture2d.cpp
        ${_vnetestbed_inc}/gl/sampler2d.h
        vertexnova/testbed/gl/sampler2d.cpp
        ${_vnetestbed_inc}/gl/framebuffer.h
        vertexnova/testbed/gl/framebuffer.cpp
        ${_vnetestbed_inc}/gl/draw.h
        vertexnova/testbed/gl/draw.cpp
        ${_vnetestbed_inc}/gl/opengl_render_adapter.h
        vertexnova/testbed/gl/opengl_render_adapter.cpp
        ${_vnetestbed_inc}/gl/opengl_render_device.h
        vertexnova/testbed/gl/opengl_render_device.cpp
        ${_vnetestbed_inc}/renderer/phong_material.h
        vertexnova/testbed/renderer/phong_material.cpp
        ${_vnetestbed_inc}/renderer/mesh_renderer.h
        vertexnova/testbed/renderer/mesh_renderer.cpp
        ${_vnetestbed_inc}/renderer/debug_renderer.h
        vertexnova/testbed/renderer/debug_renderer.cpp
        ${_vnetestbed_inc}/renderer/core_renderer.h
        vertexnova/testbed/renderer/core_renderer.cpp
    )
endif()

# ImGui layer (docking + viewports)
set(_vnetestbed_with_imgui OFF)
if(VNE_TESTBED_IMGUI_AVAILABLE AND (VNE_TESTBED_OPENGL OR VNE_TESTBED_OPENGLES) AND TARGET imgui)
    set(_vnetestbed_with_imgui ON)
    list(APPEND _vnetestbed_files
        ${_vnetestbed_inc}/imgui/imgui_layer.h
        vertexnova/testbed/imgui/imgui_layer.cpp
        ${_vnetestbed_inc}/imgui/imgui_event_listener.h
        vertexnova/testbed/imgui/imgui_event_listener.cpp
        ${_vnetestbed_inc}/imgui/imgui_key_mapping.h
        vertexnova/testbed/imgui/imgui_key_mapping.cpp
    )
endif()

add_library(vnetestbed STATIC ${_vnetestbed_files})
add_library(vne::testbed ALIAS vnetestbed)
source_group(TREE ${PROJECT_SOURCE_DIR} FILES ${_vnetestbed_files})

target_include_directories(vnetestbed
    PUBLIC
        $<BUILD_INTERFACE:${VNE_INCLUDE_DIR}>
        $<BUILD_INTERFACE:${VNE_SRC_DIR}>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(vnetestbed
    PUBLIC
        vne::testbed::Warnings
        vne::testbed::BuildSettings
        # Build-tree only: installed consumers should not inherit ENABLE_ASAN.
        $<BUILD_INTERFACE:vne::testbed::Sanitizers>
)

if(TARGET vne::common)
    target_link_libraries(vnetestbed PUBLIC vne::common)
endif()
if(TARGET vne::logging)
    target_link_libraries(vnetestbed PUBLIC vne::logging)
    target_compile_definitions(vnetestbed PUBLIC VNE_TESTBED_LOGGING)
endif()
if(TARGET glfw)
    target_link_libraries(vnetestbed PUBLIC glfw)
endif()
if(TARGET vne::events)
    target_link_libraries(vnetestbed PUBLIC vne::events)
    target_compile_definitions(vnetestbed PUBLIC VNE_TESTBED_EVENTS)
endif()
# vne::math is required: debug_draw.h uses vne::math::Vec3f
if(NOT TARGET vne::math)
    message(FATAL_ERROR "vnetestbed requires vne::math. Add vne::math before vnetestbed.")
endif()
target_link_libraries(vnetestbed PUBLIC vne::math)
if(TARGET vne::scene)
    target_link_libraries(vnetestbed PUBLIC vne::scene)
endif()
if(TARGET vne::interaction)
    target_link_libraries(vnetestbed PUBLIC vne::interaction)
endif()

if(VNE_TESTBED_OPENGL)
    message(STATUS "VNE_TESTBED_OPENGL: ON - adding gl/ primitives and demo layers")
    target_compile_definitions(vnetestbed PUBLIC VNE_TESTBED_OPENGL)
elseif(VNE_TESTBED_OPENGLES)
    message(STATUS "VNE_TESTBED_OPENGLES: ON - adding gl/ primitives and demo layers (ES 3.0)")
    target_compile_definitions(vnetestbed PUBLIC VNE_TESTBED_OPENGLES)
else()
    message(STATUS "VNE_TESTBED_OPENGL / VNE_TESTBED_OPENGLES: OFF - skipping gl/ and demo layers")
endif()
if(VNE_TESTBED_OPENGL OR VNE_TESTBED_OPENGLES)
    target_link_libraries(vnetestbed PUBLIC glad::glad)
    if(TARGET vne::interaction)
        target_compile_definitions(vnetestbed PUBLIC VNE_TESTBED_INTERACTION)
        message(STATUS "VNE_TESTBED_INTERACTION: ON")
    endif()
endif()

if(_vnetestbed_with_imgui)
    target_link_libraries(vnetestbed PUBLIC imgui)
    target_compile_definitions(vnetestbed PUBLIC VNE_TESTBED_IMGUI)
    message(STATUS "VNE_TESTBED_IMGUI: ON - ImGui layer with docking and viewports")
endif()
if(VNE_TESTBED_HAVE_VNEIO)
    target_link_libraries(vnetestbed PUBLIC vne::io)
    target_compile_definitions(vnetestbed PUBLIC VNE_TESTBED_VNEIO)
endif()

target_compile_features(vnetestbed PUBLIC cxx_std_20)
