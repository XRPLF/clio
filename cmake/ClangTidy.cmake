# cspell:words ctcache
#[===================================================================[
   Run clang-tidy while compiling, with the lint option.

   CLIO_CLANG_TIDY_BIN selects the clang-tidy binary,
   and clang-tidy-cache (https://github.com/matus-chochlik/ctcache) is used when installed.
#]===================================================================]

include_guard(GLOBAL)
include(Options)

if(NOT lint)
    return()
endif()

if(DEFINED ENV{CLIO_CLANG_TIDY_BIN})
    set(clang_tidy_bin "$ENV{CLIO_CLANG_TIDY_BIN}")
    if(NOT EXISTS "${clang_tidy_bin}" OR IS_DIRECTORY "${clang_tidy_bin}")
        message(
            FATAL_ERROR
            "$ENV{CLIO_CLANG_TIDY_BIN} no such file. Check CLIO_CLANG_TIDY_BIN env variable"
        )
    endif()
    message(STATUS "Using clang-tidy from CLIO_CLANG_TIDY_BIN")
else()
    find_program(CLANG_TIDY_PATH NAMES "clang-tidy-20" "clang-tidy" REQUIRED)
    set(clang_tidy_bin "${CLANG_TIDY_PATH}")
endif()

find_program(CLANG_TIDY_CACHE_PATH NAMES "clang-tidy-cache")
if(CLANG_TIDY_CACHE_PATH)
    set(CMAKE_CXX_CLANG_TIDY
        "${CLANG_TIDY_CACHE_PATH}"
        "${clang_tidy_bin}"
        --quiet
    )
else()
    set(CMAKE_CXX_CLANG_TIDY "${clang_tidy_bin}" --quiet)
endif()
message(STATUS "Using clang-tidy: ${CMAKE_CXX_CLANG_TIDY}")
