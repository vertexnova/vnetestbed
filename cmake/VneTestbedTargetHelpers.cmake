#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Interface libraries used by the vnetestbed target.
#
# Defines:
#   TestbedWarnings       (alias vne::testbed::Warnings)       warning flags
#   TestbedBuildSettings  (alias vne::testbed::BuildSettings)  C++20, build type and platform definitions
#
# Reads:  VNE_PLATFORM_DEFINITION, WARNINGS_AS_ERRORS

add_library(TestbedWarnings INTERFACE)
include(ProjectWarnings)
set_project_warnings(TestbedWarnings)
# MSVC C4251: exported vnescene classes (DLL) hold std::string, vne::math types and shared_ptr, which are not built
# with a DLL interface. The warning is expected for consumers, also with WARNINGS_AS_ERRORS.
if(MSVC)
    target_compile_options(TestbedWarnings INTERFACE /wd4251)
endif()
add_library(vne::testbed::Warnings ALIAS TestbedWarnings)

add_library(TestbedBuildSettings INTERFACE)
target_compile_features(TestbedBuildSettings INTERFACE cxx_std_20)
target_compile_definitions(TestbedBuildSettings INTERFACE ${VNE_PLATFORM_DEFINITION})
if(CMAKE_BUILD_TYPE MATCHES "^(Debug|Release|RelWithDebInfo|MinSizeRel)$")
    string(TOUPPER "VNE_BUILD_TYPE_${CMAKE_BUILD_TYPE}" _vnetestbed_build_type_definition)
    target_compile_definitions(TestbedBuildSettings INTERFACE ${_vnetestbed_build_type_definition})
endif()
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(TestbedBuildSettings INTERFACE VNE_DEVELOPER_BUILD)
endif()
add_library(vne::testbed::BuildSettings ALIAS TestbedBuildSettings)
