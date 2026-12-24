#[===================================================================[
   Clio's version, its git branch and commit, and the build date.

   Debug builds append +DEBUG to CLIO_VERSION through $<CONFIG:Debug>,
   where it is used.
#]===================================================================]

include_guard(GLOBAL)

find_package(Git)

set(GIT_BUILD_BRANCH "")
set(GIT_COMMIT_HASH "")

if(DEFINED ENV{GITHUB_BRANCH_NAME})
    set(GIT_BUILD_BRANCH "$ENV{GITHUB_BRANCH_NAME}")
    set(GIT_COMMIT_HASH "$ENV{GITHUB_HEAD_SHA}")
elseif(Git_FOUND AND EXISTS "${PROJECT_SOURCE_DIR}/.git")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse --abbrev-ref HEAD
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        OUTPUT_VARIABLE GIT_BUILD_BRANCH
        OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY
    )

    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        OUTPUT_VARIABLE GIT_COMMIT_HASH
        OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY
    )
endif()

string(TIMESTAMP BUILD_DATE "%Y%m%d%H%M%S")

message(STATUS "Git branch: ${GIT_BUILD_BRANCH}")
message(STATUS "Git commit hash: ${GIT_COMMIT_HASH}")
message(STATUS "Build date: ${BUILD_DATE}")

if(
    DEFINED ENV{FORCE_CLIO_VERSION}
    AND NOT "$ENV{FORCE_CLIO_VERSION}" STREQUAL ""
)
    message(
        STATUS
        "Using explicitly provided '$ENV{FORCE_CLIO_VERSION}' as Clio version"
    )

    set(CLIO_VERSION "$ENV{FORCE_CLIO_VERSION}")
    set(DOC_CLIO_VERSION "$ENV{FORCE_CLIO_VERSION}")
else()
    message(
        STATUS
        "Using 'YYYYMMDDHMS-<branch>-<git short rev>' as Clio version"
    )

    if(GIT_COMMIT_HASH STREQUAL "")
        message(
            FATAL_ERROR
            "Unable to determine Clio version without git, set FORCE_CLIO_VERSION"
        )
    endif()

    string(SUBSTRING "${GIT_COMMIT_HASH}" 0 7 git_commit_hash_short)

    # Debian package versions may only contain alphanumerics and '.+~-'
    string(
        REGEX REPLACE "[^a-zA-Z0-9.+~-]"
        "."
        sanitized_build_branch
        "${GIT_BUILD_BRANCH}"
    )

    set(CLIO_VERSION
        "${BUILD_DATE}-${sanitized_build_branch}-${git_commit_hash_short}"
    )
    set(DOC_CLIO_VERSION "develop")
endif()

message(STATUS "Build version: ${CLIO_VERSION}")
