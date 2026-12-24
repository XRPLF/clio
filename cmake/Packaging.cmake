#[===================================================================[
   Debian packaging with CPack: 'package' target.
#]===================================================================]

include_guard(GLOBAL)
include(Options)
include(Version)

set(CPACK_PACKAGING_INSTALL_PREFIX "/opt/clio")
set(CPACK_PACKAGE_VERSION "${CLIO_VERSION}")
# CPack reads the version at configure time,
# so only a single-config Debug build can be marked.
if(NOT is_multiconfig AND CMAKE_BUILD_TYPE STREQUAL "Debug")
    string(APPEND CPACK_PACKAGE_VERSION "+DEBUG")
endif()
set(CPACK_STRIP_FILES TRUE)

set(CPACK_GENERATOR "DEB")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/XRPLF/clio")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Ripple Labs Inc. <support@ripple.com>")

set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)

set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
# Not a shared library, so shlibdeps can't detect it: Clio needs a CA bundle to start.
set(CPACK_DEBIAN_PACKAGE_DEPENDS "ca-certificates")

set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA "${PROJECT_SOURCE_DIR}/package/postinst")

# We must replace "-" with "~" otherwise dpkg will sort "X.Y.Z-b1" as greater than "X.Y.Z"
string(REPLACE "-" "~" CPACK_DEBIAN_PACKAGE_VERSION "${CPACK_PACKAGE_VERSION}")

include(CPack)
