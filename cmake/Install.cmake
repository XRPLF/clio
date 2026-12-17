#[===================================================================[
   Install rules for clio_server, its config and its systemd service.
#]===================================================================]

include_guard(GLOBAL)

# Also the placeholder in package/clio.service.in.
set(CLIO_INSTALL_DIR "/opt/clio")
set(CMAKE_INSTALL_PREFIX
    "${CLIO_INSTALL_DIR}"
    CACHE PATH
    "Install prefix"
    FORCE
)

set(CPACK_PACKAGING_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

include(GNUInstallDirs)

install(TARGETS clio_server DESTINATION "${CMAKE_INSTALL_BINDIR}")

file(
    READ "${PROJECT_SOURCE_DIR}/docs/examples/config/example-config.json"
    config
)
string(REGEX REPLACE "./clio_log" "/var/log/clio/" config "${config}")
file(WRITE "${PROJECT_BINARY_DIR}/install-config.json" "${config}")
install(
    FILES "${PROJECT_BINARY_DIR}/install-config.json"
    DESTINATION etc
    RENAME config.json
)

configure_file(
    "${PROJECT_SOURCE_DIR}/package/clio.service.in"
    "${PROJECT_BINARY_DIR}/clio.service"
)
install(
    FILES "${PROJECT_BINARY_DIR}/clio.service"
    DESTINATION /lib/systemd/system
)
