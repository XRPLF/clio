#[===================================================================[
   Apply sanitizer flags built by the Conan profile.

   Parsing, validation, and flag construction are performed in
   conan/profiles/sanitizers. This module reads the following CMake variables
   injected by the Conan toolchain via extra_variables:

   - SANITIZERS:                The active sanitizers (e.g. "address").
   - SANITIZERS_COMPILER_FLAGS: Space-separated compiler flags.
   - SANITIZERS_LINKER_FLAGS:   Space-separated linker flags.

   The flags are applied to the 'clio_options' interface library. The runtime
   options and suppressions in sanitizers/suppressions are compiled into every
   executable that links it. Clio follows xrpld's setup, see
   https://github.com/XRPLF/xrpld/blob/develop/docs/build/sanitizers.md
#]===================================================================]

include_guard(GLOBAL)
include(CompilationEnv)

if(NOT SANITIZERS_ENABLED)
    return()
endif()

message(STATUS "=== Configuring sanitizers ===")
message(STATUS "  SANITIZERS: ${SANITIZERS}")
message(STATUS "  Compile flags: ${SANITIZERS_COMPILER_FLAGS}")
message(STATUS "  Link flags: ${SANITIZERS_LINKER_FLAGS}")

# Flags arrive as space-separated strings; split into CMake lists before use
separate_arguments(
    sanitizers_compiler_flags
    UNIX_COMMAND
    "${SANITIZERS_COMPILER_FLAGS}"
)
separate_arguments(
    sanitizers_linker_flags
    UNIX_COMMAND
    "${SANITIZERS_LINKER_FLAGS}"
)

# The check reports defined behavior, which the dependencies use by design.
if(is_any_clang AND SANITIZERS MATCHES "undefinedbehavior")
    set(clio_only_flag "-fsanitize=unsigned-integer-overflow")
    list(APPEND sanitizers_compiler_flags "${clio_only_flag}")
    list(APPEND sanitizers_linker_flags "${clio_only_flag}")
    message(STATUS "  Clio only: ${clio_only_flag}")

    # Clio compiles the headers of the dependencies, so an ignore list turns
    # the check off for them. conanfile.py puts the include folders of the
    # packages in DEPENDENCY_INCLUDE_DIRS.
    set(conan_ignorelist "[unsigned-integer-overflow]\n")
    foreach(include_dir IN LISTS DEPENDENCY_INCLUDE_DIRS)
        string(APPEND conan_ignorelist "src:${include_dir}/*\n")
    endforeach()
    set(conan_ignorelist_path
        "${PROJECT_BINARY_DIR}/sanitizer-ignorelist-conan.txt"
    )
    file(
        CONFIGURE
        OUTPUT "${conan_ignorelist_path}"
        CONTENT "${conan_ignorelist}"
        @ONLY
    )
    list(
        APPEND sanitizers_compiler_flags
        "-fsanitize-ignorelist=${conan_ignorelist_path}"
    )
    message(STATUS "  Conan ignorelist: ${conan_ignorelist_path}")
endif()

target_compile_options(
    clio_options
    INTERFACE
        $<$<COMPILE_LANGUAGE:CXX>:${sanitizers_compiler_flags}>
        $<$<COMPILE_LANGUAGE:C>:${sanitizers_compiler_flags}>
)
target_link_options(clio_options INTERFACE ${sanitizers_linker_flags})

# Compile the runtime options and suppressions of each active sanitizer into
# every executable through the runtime's default hooks, so that a binary needs
# no files and no *SAN_OPTIONS. The variables still override them.
set(hook_names)
if(SANITIZERS MATCHES "address")
    list(APPEND hook_names asan lsan)
endif()
if(SANITIZERS MATCHES "thread")
    list(APPEND hook_names tsan)
endif()
if(SANITIZERS MATCHES "undefinedbehavior")
    list(APPEND hook_names ubsan)
endif()

set(suppressions_dir "${PROJECT_SOURCE_DIR}/sanitizers/suppressions")
foreach(name IN LISTS hook_names)
    set(options_file "${suppressions_dir}/runtime-${name}-options.txt")
    set(suppressions_file "${suppressions_dir}/${name}.supp")
    set_property(
        DIRECTORY
        APPEND
        PROPERTY
            CMAKE_CONFIGURE_DEPENDS "${options_file}" "${suppressions_file}"
    )
    file(STRINGS "${options_file}" options)
    list(JOIN options ":" options)
    file(READ "${suppressions_file}" suppressions)

    set(hooks_file "${PROJECT_BINARY_DIR}/sanitizer_hooks_${name}.cpp")
    configure_file(
        "${CMAKE_CURRENT_LIST_DIR}/SanitizerHooks.cpp.in"
        "${hooks_file}"
        @ONLY
    )
    target_sources(
        clio_options
        INTERFACE
            "$<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:${hooks_file}>"
    )
endforeach()
message(STATUS "  Default options and suppressions: ${hook_names}")
