cmake_minimum_required(VERSION 4.0)

project(
    clio
    HOMEPAGE_URL "https://github.com/XRPLF/clio"
    DESCRIPTION "An XRP Ledger API Server"
)

# Prepended, so that a parent project's modules cannot shadow ours.
list(
    PREPEND CMAKE_MODULE_PATH
    "${PROJECT_SOURCE_DIR}/cmake"
    "${PROJECT_SOURCE_DIR}/cmake/shared"
)

include(Options)
include(Coverage)
include(Ccache)
include(ClangTidy)
include(Settings)
include(Linker)
include(Sanitizers)

include(Docs)
if(docs_only)
    return()
endif()

include(Dependencies)
include(PatchNixBinary)
include(Version)

if(tests)
    enable_testing()
endif()

add_subdirectory(src)
add_subdirectory(tests)
if(benchmark)
    add_subdirectory(benchmarks)
endif()
if(snapshot)
    add_subdirectory(tools/snapshot)
endif()

include(Install)
if(package)
    include(Packaging)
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
