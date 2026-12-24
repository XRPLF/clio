#[===================================================================[
   The 'docs' target, configured with the docs or docs_only option.

   The HTML goes to <build-dir>/docs/html.
#]===================================================================]

include_guard(GLOBAL)
include(Options)
include(Version)

if(NOT docs AND NOT docs_only)
    return()
endif()

find_package(Doxygen REQUIRED)

# The placeholders in docs/Doxyfile,
# which pre-commit-hooks/check-doxygen-docs.sh fills in too.
set(SOURCE "${PROJECT_SOURCE_DIR}")
set(USE_DOT "YES")
set(LINT "NO")
set(EXCLUDES "")

set(docs_dir "${PROJECT_BINARY_DIR}/docs")
set(doxyfile "${docs_dir}/Doxyfile")

configure_file("${PROJECT_SOURCE_DIR}/docs/Doxyfile" "${doxyfile}")
add_custom_target(
    docs
    COMMAND Doxygen::doxygen "${doxyfile}"
    WORKING_DIRECTORY "${docs_dir}"
    COMMENT "Generating API documentation with Doxygen"
    VERBATIM
)
