# cspell:words multiconfig
#[===================================================================[
   Options and sanity checks.
#]===================================================================]

include_guard(GLOBAL)
include(CompilationEnv)

option(verbose "Verbose build" FALSE)
option(tests "Build unit tests" FALSE)
option(integration_tests "Build integration tests" FALSE)
option(benchmark "Build benchmarks" FALSE)
option(docs "Generate doxygen docs" FALSE)
option(docs_only "Configure only the 'docs' target" FALSE)
option(
    coverage
    "Instrument the build and add the 'coverage_report' target"
    FALSE
)
set(coverage_format
    "html-details"
    CACHE STRING
    "Format of the coverage report: html-details, html, xml, json, lcov or txt"
)
set(coverage_extra_args "" CACHE STRING "Additional arguments for gcovr")
option(package "Create distribution packages" FALSE)
option(lint "Run clang-tidy checks during compilation" FALSE)
option(pch "Precompile the most widely included headers" TRUE)
option(snapshot "Build snapshot tool" FALSE)
option(
    time_trace
    "Build using -ftime-trace to create compiler trace reports"
    FALSE
)

if(verbose)
    set(CMAKE_VERBOSE_MAKEFILE TRUE)
endif()

get_property(is_multiconfig GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)

# Only Debug and Release are supported.
if(is_multiconfig)
    set(CMAKE_CONFIGURATION_TYPES "Debug;Release" CACHE STRING "" FORCE)
else()
    unset(CMAKE_CONFIGURATION_TYPES CACHE)
    if(NOT CMAKE_BUILD_TYPE)
        message(STATUS "CMAKE_BUILD_TYPE not set, defaulting to Release")
        set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
    elseif(NOT CMAKE_BUILD_TYPE MATCHES "^(Debug|Release)$")
        message(
            FATAL_ERROR
            "Unsupported CMAKE_BUILD_TYPE '${CMAKE_BUILD_TYPE}', use Debug or Release"
        )
    endif()
endif()

if(is_llvm_clang)
    if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 16)
        message(FATAL_ERROR "Clang 16+ required for building clio")
    endif()
elseif(is_apple_clang)
    if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 15)
        message(FATAL_ERROR "AppleClang 15+ required for building clio")
    endif()
elseif(is_gcc)
    if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 12)
        message(FATAL_ERROR "GCC 12+ required for building clio")
    endif()
else()
    message(
        FATAL_ERROR
        "Supported compilers: AppleClang 15+, Clang 16+, GCC 12+"
    )
endif()

if(coverage)
    if(NOT tests)
        message(FATAL_ERROR "coverage=ON requires tests=ON")
    endif()
    if(NOT is_multiconfig AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
        message(
            WARNING
            "Code coverage results with an optimised (non-Debug) build may be misleading"
        )
    endif()
endif()

if(time_trace AND NOT is_any_clang)
    message(FATAL_ERROR "Clang or AppleClang is required to use `-ftime-trace`")
endif()
