cmake_minimum_required(VERSION 4.0)

project(
    clio
    VERSION ${CLIO_VERSION}
    HOMEPAGE_URL "https://github.com/XRPLF/clio"
    DESCRIPTION "An XRP Ledger API Server"
)

# =========================== Options ====================================== #
option(verbose "Verbose build" FALSE)
option(tests "Build unit tests" FALSE)
option(integration_tests "Build integration tests" FALSE)
option(benchmark "Build benchmarks" FALSE)
option(docs "Generate doxygen docs" FALSE)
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
option(snapshot "Build snapshot tool" FALSE)
option(
    time_trace
    "Build using -ftime-trace to create compiler trace reports"
    FALSE
)

# ========================================================================== #
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)
# Nothing imports C++ modules, so don't scan the sources for them.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# Prepended, so that a parent project's modules cannot shadow ours.
list(
    PREPEND CMAKE_MODULE_PATH
    "${PROJECT_SOURCE_DIR}/cmake"
    "${PROJECT_SOURCE_DIR}/cmake/shared"
)

# Include required modules
include(CompilationEnv)
include(Coverage)
include(Ccache)
include(CheckCXXCompilerFlag)
include(ClangTidy)
include(Linker)

add_library(clio_options INTERFACE)
target_compile_features(clio_options INTERFACE cxx_std_23)
target_include_directories(clio_options INTERFACE ${CMAKE_SOURCE_DIR}/src)

if(is_linux)
    # Note: -static-libstdc++ can statically link both libstdc++ and libc++
    target_link_libraries(clio_options INTERFACE -static-libstdc++)
endif()

# On aarch64, libatomic is required for atomic operations. It is not needed on x86_64.
# Linking it statically on Linux
if(is_arm64 AND is_linux)
    target_link_options(
        clio_options
        INTERFACE -Wl,--push-state -Wl,-Bstatic -latomic -Wl,--pop-state
    )
endif()

# Apply sanitizer instrumentation if requested.
include(Sanitizers)

if(verbose)
    set(CMAKE_VERBOSE_MAKEFILE TRUE)
endif()

# Clio tweaks and checks
include(CheckCompiler)
include(Settings)
include(PatchNixBinary)

# Clio deps
include(deps/Boost)
include(deps/cassandra)
include(deps/libbacktrace)
include(deps/libfmt)
include(deps/libxrpl)
include(deps/OpenSSL)
include(deps/rpcspec)
include(deps/spdlog)
include(deps/Threads)

add_subdirectory(src)
add_subdirectory(tests)

if(benchmark)
    add_subdirectory(benchmarks)
endif()

# Generate `docs` target for doxygen documentation if enabled Note: use `make docs` to generate the documentation
if(docs)
    add_subdirectory(docs)
endif()

include(install/install)
if(package)
    include(ClioPackage)
endif()

if(snapshot)
    add_subdirectory(tools/snapshot)
endif()

separate_arguments(extra_args NATIVE_COMMAND "${coverage_extra_args}")
add_coverage_report(
    coverage_report
    FORMAT ${coverage_format}
    EXCLUDE
        benchmarks/
        tests/
        src/data/cassandra/
        src/data/CassandraBackend.hpp
        src/data/BackendFactory.*
        "${PROJECT_BINARY_DIR}/src/rpc/rpcspec-instantiations/"
    DEPENDS clio_tests
    EXTRA_ARGS ${extra_args}
)
