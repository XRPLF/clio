include_guard(GLOBAL)

find_package(Git)

set(GIT_BUILD_BRANCH "")
set(GIT_COMMIT_HASH "")

if(DEFINED ENV{GITHUB_BRANCH_NAME})
    set(GIT_BUILD_BRANCH $ENV{GITHUB_BRANCH_NAME})
    set(GIT_COMMIT_HASH $ENV{GITHUB_HEAD_SHA})
elseif(Git_FOUND AND EXISTS "${CMAKE_CURRENT_LIST_DIR}/../.git")
    execute_process(
        COMMAND ${GIT_EXECUTABLE} rev-parse --abbrev-ref HEAD
        WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/..
        OUTPUT_VARIABLE GIT_BUILD_BRANCH
        OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY
    )

    execute_process(
        COMMAND ${GIT_EXECUTABLE} rev-parse HEAD
        WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/..
        OUTPUT_VARIABLE GIT_COMMIT_HASH
        OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY
    )
endif()

execute_process(
    COMMAND date +%Y%m%d%H%M%S
    WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/..
    OUTPUT_VARIABLE BUILD_DATE
    OUTPUT_STRIP_TRAILING_WHITESPACE
    COMMAND_ERROR_IS_FATAL ANY
)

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

    string(SUBSTRING ${GIT_COMMIT_HASH} 0 7 GIT_COMMIT_HASH_SHORT)

    # Debian package versions may only contain alphanumerics and '.+~-'
    string(
        REGEX REPLACE "[^a-zA-Z0-9.+~-]"
        "."
        SANITIZED_BUILD_BRANCH
        "${GIT_BUILD_BRANCH}"
    )

    set(CLIO_VERSION
        "${BUILD_DATE}-${SANITIZED_BUILD_BRANCH}-${GIT_COMMIT_HASH_SHORT}"
    )
    set(DOC_CLIO_VERSION "develop")
endif()

if(CMAKE_BUILD_TYPE MATCHES Debug)
    set(CLIO_VERSION "${CLIO_VERSION}+DEBUG")
endif()

message(STATUS "Build version: ${CLIO_VERSION}")
