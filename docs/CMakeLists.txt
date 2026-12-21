cmake_minimum_required(VERSION 4.0)
project(docs)

include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/Version.cmake)

# Generate `docs` target for doxygen documentation
# Note: use `cmake --build . --target docs` from your `build` directory to generate the documentation
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/Docs.cmake)
