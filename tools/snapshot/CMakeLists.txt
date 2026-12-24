# Build snapshot tool needed to be installed before building: go protoc-gen-go protoc-gen-go-grpc

set(go_executable "go")
set(go_source_dir "${CMAKE_CURRENT_SOURCE_DIR}")
# Conan's CMakeDeps names the package folder of each configuration.
set(proto_inc_dir
    "$<IF:$<CONFIG:Debug>,${xrpl_PACKAGE_FOLDER_DEBUG},${xrpl_PACKAGE_FOLDER_RELEASE}>/include/xrpl/proto"
)
set(proto_source_dir "${proto_inc_dir}/org/xrpl/rpc/v1")
set(go_output "${PROJECT_BINARY_DIR}/clio_snapshot")
file(GLOB_RECURSE go_sources CONFIGURE_DEPENDS "${go_source_dir}/*.go")

set(proto_names
    xrp_ledger
    ledger
    get_ledger
    get_ledger_entry
    get_ledger_data
    get_ledger_diff
)

execute_process(
    COMMAND "${go_executable}" env GOPATH
    OUTPUT_VARIABLE gopath
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

# Target Go package path
set(go_import_path "org/xrpl/rpc/v1")

# The --go_opt and --go-grpc_opt mappings of each proto file
set(go_opts)
set(grpc_opts)
foreach(name IN LISTS proto_names)
    list(
        APPEND go_opts
        "--go_opt=M${go_import_path}/${name}.proto=${go_import_path}"
    )
    list(
        APPEND grpc_opts
        "--go-grpc_opt=M${go_import_path}/${name}.proto=${go_import_path}"
    )
endforeach()

set(generated_go_files)
foreach(name IN LISTS proto_names)
    set(proto "${proto_source_dir}/${name}.proto")
    set(generated_go_file "${go_source_dir}/${go_import_path}/${name}.pb.go")
    add_custom_command(
        OUTPUT "${generated_go_file}"
        COMMAND
            protoc ${go_opts} ${grpc_opts} "--go-grpc_out=${go_source_dir}"
            "-I${proto_inc_dir}" "${proto}"
            "--plugin=${gopath}/bin/protoc-gen-go"
            "--plugin=${gopath}/bin/protoc-gen-go-grpc"
            "--go_out=${go_source_dir}/"
        DEPENDS "${proto}"
        COMMENT "Generating Go code for ${name}.proto"
        VERBATIM
    )
    list(APPEND generated_go_files "${generated_go_file}")
endforeach()

add_custom_target(build_clio_snapshot ALL DEPENDS run_go_tests "${go_output}")

add_custom_target(
    run_go_tests
    COMMAND "${go_executable}" test ./...
    WORKING_DIRECTORY "${go_source_dir}"
    DEPENDS ${generated_go_files}
    COMMENT "Running clio_snapshot unittests"
    VERBATIM
)

add_custom_command(
    OUTPUT "${go_output}"
    COMMAND "${go_executable}" build -o "${go_output}" "${go_source_dir}"
    WORKING_DIRECTORY "${go_source_dir}"
    DEPENDS ${go_sources}
    COMMENT "Building clio_snapshot"
    VERBATIM
)
