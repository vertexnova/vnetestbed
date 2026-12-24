#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# API documentation target vnetestbed_doc_doxygen (ENABLE_DOXYGEN=ON), built from docs/doxyfile.in.

if(NOT ENABLE_DOXYGEN)
    return()
endif()

find_package(Doxygen QUIET OPTIONAL_COMPONENTS dot)
if(NOT Doxygen_FOUND)
    message(STATUS "Doxygen not found. Install doxygen to build documentation.")
    return()
endif()

set(DOXYGEN_HAVE_DOT ${DOXYGEN_DOT_FOUND})
configure_file(${PROJECT_SOURCE_DIR}/docs/doxyfile.in ${CMAKE_BINARY_DIR}/doxyfile @ONLY)
add_custom_target(vnetestbed_doc_doxygen ALL
    COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_BINARY_DIR}/doxyfile
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Generating API documentation with Doxygen"
    VERBATIM)
message(STATUS "Doxygen target: vnetestbed_doc_doxygen")
