cmake_minimum_required(VERSION 3.20)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

project(TINYP LANGUAGES CXX)

set(TINYP_OUT_DIR ${TINYP_BINARY_DIR}/out)

set(TINYP_INCLUDE_DIR "${TINYP_SOURCE_DIR}/include")
include_directories(${TINYP_INCLUDE_DIR})

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${TINYP_OUT_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${TINYP_OUT_DIR}/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${TINYP_OUT_DIR}/lib)

# Directory-scoped, matching the include_directories() above: this reaches the
# two subdirectories added below and nothing else, so an embedding project keeps
# its own warning configuration for its own targets.  Kept out of CMAKE_CXX_FLAGS
# so that a caller-supplied -D flag still composes with it rather than replacing
# it.  GCC/Clang spelling only - this project targets Linux.
add_compile_options(-Wall -Wextra)

add_subdirectory(tinyp)
add_subdirectory(tinyp_tool)

# Off by default when TinyP is embedded via 'add_subdirectory' - the check is for
# this project, not for whatever consumes it.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(TINYP_BUILD_TESTING_DEFAULT ON)
else()
    set(TINYP_BUILD_TESTING_DEFAULT OFF)
endif()

option(TINYP_BUILD_TESTING "Register the README example check with CTest" ${TINYP_BUILD_TESTING_DEFAULT})

if(TINYP_BUILD_TESTING)
    enable_testing()

    # Not REQUIRED: a missing interpreter should cost the check, not the build.
    find_package(Python3 COMPONENTS Interpreter)

    if(Python3_Interpreter_FOUND)
        # 'readme_examples' keeps the documentation honest; 'regression_cases'
        # covers the edges the README deliberately leaves out.
        add_test(NAME readme_examples
            COMMAND Python3::Interpreter
                    "${TINYP_SOURCE_DIR}/scripts/check_transcripts.py"
                    --file "${TINYP_SOURCE_DIR}/README.md"
                    --bindir "$<TARGET_FILE_DIR:tinyp_tool>")

        add_test(NAME regression_cases
            COMMAND Python3::Interpreter
                    "${TINYP_SOURCE_DIR}/scripts/check_transcripts.py"
                    --file "${TINYP_SOURCE_DIR}/tests/regression.md"
                    --bindir "$<TARGET_FILE_DIR:tinyp_tool>")
    else()
        message(STATUS "Python3 not found - the transcript checks will not be registered")
    endif()
endif()
