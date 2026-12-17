#[===================================================================[
   Third-party dependencies of Clio, all provided by Conan.

   The packages that only tests and benchmarks use are found where they are used.
#]===================================================================]

include_guard(GLOBAL)
include(Settings)

set(Boost_USE_STATIC_LIBS ON)
set(Boost_USE_STATIC_RUNTIME ON)

find_package(
    Boost
    1.82
    REQUIRED
    CONFIG
    COMPONENTS program_options system log log_setup
)

find_package(cassandra-cpp-driver REQUIRED CONFIG)

if(NOT SANITIZERS)
    target_compile_definitions(clio_options INTERFACE BOOST_STACKTRACE_LINK)
    target_compile_definitions(
        clio_options
        INTERFACE BOOST_STACKTRACE_USE_BACKTRACE
    )
    find_package(libbacktrace REQUIRED CONFIG)
else()
    # Some sanitizers (TSAN and ASAN for sure) can't be used with libbacktrace because they have their own backtracing
    # capabilities and there are conflicts. In any case, this makes sure Clio code knows that backtrace is not
    # available. See relevant conan profiles for sanitizers where we disable stacktrace in Boost explicitly.
    target_compile_definitions(clio_options INTERFACE CLIO_WITHOUT_STACKTRACE)
    message(STATUS "Sanitizer enabled, disabling stacktrace")
endif()

find_package(fmt REQUIRED CONFIG)

find_package(xrpl REQUIRED CONFIG)

find_package(OpenSSL 3 REQUIRED CONFIG)
set_target_properties(
    OpenSSL::SSL
    PROPERTIES INTERFACE_COMPILE_DEFINITIONS OPENSSL_NO_SSL2
)

find_package(xrpl-rpc-spec REQUIRED CONFIG)

find_package(spdlog REQUIRED)
if(NOT TARGET spdlog::spdlog)
    message(FATAL_ERROR "spdlog::spdlog target not found")
endif()

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)
