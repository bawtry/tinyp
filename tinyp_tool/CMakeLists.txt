set(SOURCES
    main.cpp
)

# runtime.list is the single source of truth for the sample inputs copied next
# to the binary, shared with the Makefile's RUNTIME_FILES.  One name per line.
set(TINYP_RUNTIME_LIST "${CMAKE_CURRENT_SOURCE_DIR}/runtime.list")
file(STRINGS ${TINYP_RUNTIME_LIST} RUNTIME_FILES)

# configure_file already re-runs CMake when a listed input changes; this adds
# the same for the list itself, so adding a name is picked up on the next build.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${TINYP_RUNTIME_LIST})

foreach(RUNTIME_FILE IN LISTS RUNTIME_FILES)
    configure_file(${RUNTIME_FILE} ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${RUNTIME_FILE} COPYONLY)
endforeach()

add_executable(tinyp_tool ${SOURCES})

target_link_libraries(tinyp_tool tinyp)
