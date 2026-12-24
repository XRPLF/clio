# cspell:words xclang
#[===================================================================[
   Compiler settings.

   The settings meant only for Clio's own code live in 'clio_options'.
   The ones set with add_link_options and CMAKE_* variables apply to every target created afterwards.
#]===================================================================]

include_guard(GLOBAL)
include(CompilationEnv)
include(Options)
include(Coverage)

set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)
set(CMAKE_COMPILE_WARNING_AS_ERROR ON)
# Nothing imports C++ modules, so don't scan the sources for them.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# Settings for Clio's own code only.
add_library(clio_options INTERFACE)
target_compile_features(clio_options INTERFACE cxx_std_23)
target_include_directories(clio_options INTERFACE "${PROJECT_SOURCE_DIR}/src")

if(is_linux)
    # Note: -static-libstdc++ can statically link both libstdc++ and libc++
    target_link_options(clio_options INTERFACE -static-libstdc++)
endif()

# libatomic is required for atomic operations on aarch64, linked statically on Linux.
# It must precede the libraries on the link line:
# protobuf links the shared libatomic,
# and mold and lld take each symbol from the first library that defines it.
if(is_arm64 AND is_linux)
    target_link_options(
        clio_options
        INTERFACE LINKER:--push-state,-Bstatic -latomic LINKER:--pop-state
    )
endif()

# The -Wno-* options must follow the options that enable those warnings.
set(compiler_flags
    -pedantic
    -Wall
    -Wcast-align
    -Wdouble-promotion
    -Wextra
    -Wformat=2
    -Wimplicit-fallthrough
    -Wmisleading-indentation
    -Wnon-virtual-dtor
    -Wnull-dereference
    -Wold-style-cast
    -Wpedantic
    -Wunreachable-code
    -Wunused
    -Wno-dangling-else
    -Wno-deprecated-declarations
    -Wno-narrowing
    -Wno-unused-but-set-variable
    # FIXME: The following bunch are needed for gcc12 atm.
    -Wno-missing-requires
    -Wno-restrict
    -Wno-null-dereference
    -Wno-maybe-uninitialized
    -Wno-unknown-warning-option # and this to work with clang
    # TODO: Address these and others in https://github.com/XRPLF/clio/issues/1273
)

# clang-tidy, which the lint option runs, doesn't know these GCC-only warnings.
if(is_gcc AND NOT lint)
    list(
        APPEND compiler_flags
        -Wduplicated-branches
        -Wduplicated-cond
        -Wlogical-op
        -Wuseless-cast
    )
endif()

if(is_any_clang)
    # gcc is too aggressive with shadowing
    # https://gcc.gnu.org/bugzilla/show_bug.cgi?id=78147
    list(APPEND compiler_flags -Wshadow)
endif()

if(is_apple_clang)
    list(APPEND compiler_flags -Wreorder-init-list)
endif()

if(SANITIZERS)
    # When building with sanitizers some compilers will actually produce extra warnings/errors. We don't want this yet,
    # at least not until we have fixed all runtime issues reported by the sanitizers. Once that is done we can start
    # removing some of these and trying to fix it in our codebase. We can never remove all of below because most of them
    # are reported from deep inside libraries like boost or libxrpl.
    #
    # TODO: Address in https://github.com/XRPLF/clio/issues/1885
    list(
        APPEND compiler_flags
        -Wno-error=tsan # Disables treating TSAN warnings as errors
        -Wno-tsan # Disables TSAN warnings (thread-safety analysis)
        -Wno-uninitialized # Disables warnings about uninitialized variables (AddressSanitizer,
        # UndefinedBehaviorSanitizer, etc.)
        -Wno-stringop-overflow # Disables warnings about potential string operation overflows (AddressSanitizer)
        -Wno-unsafe-buffer-usage # Disables warnings about unsafe memory operations (AddressSanitizer)
        -Wno-frame-larger-than # Disables warnings about stack frame size being too large (AddressSanitizer)
        -Wno-unused-function # Disables warnings about unused functions (LeakSanitizer, memory-related issues)
        -Wno-unused-but-set-variable # Disables warnings about unused variables (MemorySanitizer)
        -Wno-thread-safety-analysis # Disables warnings related to thread safety usage (ThreadSanitizer)
        -Wno-thread-safety # Disables warnings related to thread safety usage (ThreadSanitizer)
        -Wno-sign-compare # Disables warnings about signed/unsigned comparison (UndefinedBehaviorSanitizer)
        -Wno-nonnull # Disables warnings related to null pointer dereferencing (UndefinedBehaviorSanitizer)
        -Wno-address # Disables warnings about address-related issues (UndefinedBehaviorSanitizer)
        -Wno-array-bounds # Disables array bounds checks (UndefinedBehaviorSanitizer)
    )
endif()

# See https://github.com/cpp-best-practices/cppbestpractices/blob/master/02-Use_the_Tools_Available.md#gcc--clang for
# the flags description

if(time_trace)
    list(APPEND compiler_flags -ftime-trace)
endif()

target_compile_options(clio_options INTERFACE ${compiler_flags})

# Add debug symbols for all builds, including Release. This is needed to get useful stack traces in production.
target_compile_options(clio_options INTERFACE -g)

# Keep -stdlib=libstdc++ off the compile commands, but preserve it for linking.
#
# Conan turns `compiler.libcxx=libstdc++` into `-stdlib=libstdc++` and puts it in CMAKE_CXX_FLAGS, which CMake passes to
# BOTH compile and link steps. On a normal Clang the compile step consumes it while choosing the C++ stdlib include
# paths. The Nixpkgs Clang wrapper (used by our CI image) supplies those paths itself (via -nostdinc++), so at compile
# time the flag is unused -> Clang errors under our -Werror. At link time the flag IS consumed (it selects the C++
# runtime), so we move it there instead of dropping it entirely.
if(
    is_nix_compiler
    AND is_linux
    AND is_any_clang
    AND CMAKE_CXX_FLAGS MATCHES "stdlib=libstdc"
)
    string(REPLACE "-stdlib=libstdc++" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    string(STRIP "${CMAKE_CXX_FLAGS}" CMAKE_CXX_FLAGS)
    add_link_options($<$<LINK_LANGUAGE:CXX>:-stdlib=libstdc++>)
endif()

target_enable_coverage(clio_options INTERFACE)

# clang-tidy, which the lint option runs, may not read the compiler's PCH.
if(pch AND NOT lint)
    target_precompile_headers(
        clio_options
        INTERFACE
            <algorithm>
            <chrono>
            <cmath>
            <format>
            <functional>
            <memory>
            <ostream>
            <random>
            <sstream>
            <string>
            <thread>
            <unordered_map>
            <vector>
    )
    # ccache cannot cache the compiles that use a PCH with a timestamp.
    if(is_any_clang)
        target_compile_options(
            clio_options
            INTERFACE "SHELL:-Xclang -fno-pch-timestamp"
        )
    endif()
endif()
