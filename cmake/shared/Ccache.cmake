# cspell:words shimgen
#[===================================================================[
   Compile through ccache when it is installed.
#]===================================================================]

include_guard(GLOBAL)
include(CompilationEnv)

find_program(CCACHE_PATH ccache)
if(NOT CCACHE_PATH)
    return()
endif()

if(NOT is_msvc)
    # Nix compilers all share one mtime; copied headers and a PCH need the sloppiness.
    set(ccache_launcher
        "${CCACHE_PATH}"
        "compiler_check=content"
        "sloppiness=include_file_ctime,include_file_mtime,pch_defines,time_macros"
    )
    set(CMAKE_C_COMPILER_LAUNCHER ${ccache_launcher})
    set(CMAKE_CXX_COMPILER_LAUNCHER ${ccache_launcher})
    message(STATUS "Using ccache: ${CCACHE_PATH}")
    return()
endif()

# Visual Studio ignores compiler launchers, so ccache masquerades as cl.exe,
# see https://github.com/ccache/ccache/wiki/MS-Visual-Studio#usage-with-cmake.
# Chocolatey installs a shim, which has to be resolved to the real executable.
if(CCACHE_PATH MATCHES "chocolatey")
    execute_process(
        COMMAND "${CCACHE_PATH}" --shimgen-noop
        OUTPUT_VARIABLE shim_output
        ERROR_QUIET
    )
    if(NOT shim_output MATCHES "path to executable: ([^\r\n]+)")
        message(WARNING "Could not resolve the ccache shim, not using ccache")
        return()
    endif()
    string(STRIP "${CMAKE_MATCH_1}" ccache_executable)
    file(TO_CMAKE_PATH "${ccache_executable}" ccache_executable)
else()
    set(ccache_executable "${CCACHE_PATH}")
endif()
message(STATUS "Using ccache: ${ccache_executable}")

file(
    COPY_FILE "${ccache_executable}"
    "${CMAKE_BINARY_DIR}/cl.exe"
    ONLY_IF_DIFFERENT
)
set(CMAKE_VS_GLOBALS
    "CLToolExe=cl.exe"
    "CLToolPath=${CMAKE_BINARY_DIR}"
    "TrackFileAccess=false"
    "UseMultiToolTask=true"
)
