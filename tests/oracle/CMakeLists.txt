# mkatoms 2.20, built from its unmodified archive as the oracle that mkatoms is compared with.
enable_language(C)

set(original_archive "${PROJECT_SOURCE_DIR}/original/mkatoms-2.20.tar.gz")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${original_archive}")
file(ARCHIVE_EXTRACT INPUT "${original_archive}" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}"
     PATTERNS mkatoms-2.20/mkatoms.c)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/config/config.h"
     CONTENT "#define HAVE_MKSTEMP 1\n")

add_executable(mkatoms220 "${CMAKE_CURRENT_BINARY_DIR}/mkatoms-2.20/mkatoms.c")
target_include_directories(mkatoms220 PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/config")
