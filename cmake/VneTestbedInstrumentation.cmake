#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Coverage and sanitizer flags for vnetestbed and its tests. Included after the dependencies, which handle
# ENABLE_COVERAGE / ENABLE_ASAN themselves. Also applies when vnetestbed is a subproject: a shared library that links
# an instrumented static dependency needs the same link flags.
#
# Defines:
#   TestbedSanitizers (alias vne::testbed::Sanitizers)  sanitizer link flags for consumers of static vnetestbed
#
# Reads:  ENABLE_COVERAGE, ENABLE_ASAN

if(ENABLE_COVERAGE AND ENABLE_ASAN)
    message(FATAL_ERROR
        "ENABLE_COVERAGE and ENABLE_ASAN cannot both be ON. "
        "Reconfigure with -DENABLE_COVERAGE=OFF or -DENABLE_ASAN=OFF.")
endif()

# gcov/lcov for CI: the .gcda files are written when the tests run.
if(ENABLE_COVERAGE)
    include(FindCoverage)
endif()

# Created before vnetestbed so src/ can link it. Empty unless ASan is active.
add_library(TestbedSanitizers INTERFACE)
add_library(vne::testbed::Sanitizers ALIAS TestbedSanitizers)

if(ENABLE_ASAN)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT WIN32)
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
        # add_link_options applies only in this directory and below. A parent executable that links static
        # vne::testbed needs the sanitizer runtime on its own link line.
        target_link_options(TestbedSanitizers INTERFACE -fsanitize=address,undefined)
    else()
        message(WARNING "ENABLE_ASAN is only supported with GCC/Clang on Linux/macOS - ignoring.")
    endif()
endif()
