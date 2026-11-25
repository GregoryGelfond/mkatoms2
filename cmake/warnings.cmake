# Every compiler and linker warning, fatal, for the targets that link mkatoms_warnings.
add_library(mkatoms_warnings INTERFACE)

if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_compile_options(mkatoms_warnings INTERFACE
        -Weverything
        -Werror
        -Wno-c++98-compat          # flags every feature newer than C++98, and the code is C++23
        -Wno-c++98-compat-pedantic # likewise, for the pedantic C++98 checks
        -Wno-padded                # reports the padding alignment requires, which is no defect
        -Wno-switch-default        # asks for a default even when every enumerator has a case,
                                   # which -Wcovered-switch-default forbids; -Wswitch-enum checks
                                   # those switches for completeness
        -Wno-lifetime-safety-invalidation # takes a reference to a container as invalidated when
                                   # the container changes, which invalidates only references to
                                   # its elements, so it refuses every fill of a caller's vector
        -Wno-lifetime-safety-lifetimebound-violation # cannot follow the object through
                                   # std::views::transform, so it rejects the mark on the answer
                                   # set's entries() and assignments(), whose misuse it diagnoses
    )
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(mkatoms_warnings INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wsign-conversion
        -Wshadow
        -Wold-style-cast
        -Wuseless-cast
        -Wduplicated-cond
        -Wduplicated-branches
        -Wlogical-op
        -Wnull-dereference
        -Wdouble-promotion
        -Wformat=2
        -Wcast-qual
        -Wcast-align=strict
        -Wimplicit-fallthrough=5
        -Wmissing-declarations
        -Wnon-virtual-dtor
        -Woverloaded-virtual
        -Wredundant-decls
        -Wundef
        -Werror
    )
else()
    message(FATAL_ERROR "mkatoms has warning flags for clang and g++, not ${CMAKE_CXX_COMPILER_ID}")
endif()

if(APPLE)
    target_link_options(mkatoms_warnings INTERFACE -Wl,-fatal_warnings)
else()
    target_link_options(mkatoms_warnings INTERFACE -Wl,--fatal-warnings)
endif()
