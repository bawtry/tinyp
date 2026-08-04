# sources.list is the single source of truth, shared with the Makefile's
# LIB_SOURCES.  One path per line, relative to this directory; no comments.
set(TINYP_SOURCES_LIST "${CMAKE_CURRENT_SOURCE_DIR}/sources.list")
file(STRINGS ${TINYP_SOURCES_LIST} SOURCES)

# file(STRINGS) does not register a dependency by itself - without this, editing
# the list leaves the generated build files stale until the cache is discarded.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${TINYP_SOURCES_LIST})

add_library(tinyp STATIC ${SOURCES})
