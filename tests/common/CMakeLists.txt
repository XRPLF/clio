add_library(clio_testing_common)

target_sources(
    clio_testing_common
    PRIVATE
        rpc/FakesAndMocks.cpp
        util/AssignRandomPort.cpp
        util/BinaryTestObject.cpp
        util/CallWithTimeout.cpp
        util/LoggerFixtures.cpp
        util/MPTokenTestObjects.cpp
        util/MockAssert.cpp
        util/StringUtils.cpp
        util/TestHttpClient.cpp
        util/TestHttpServer.cpp
        util/TestObject.cpp
        util/TestWebSocketClient.cpp
        util/TestWsServer.cpp
)

find_package(GTest REQUIRED)
enable_testing()
include(GoogleTest)

target_include_directories(clio_testing_common PUBLIC .)
target_link_libraries(
    clio_testing_common
    PUBLIC clio_app gtest::gtest
    PRIVATE spdlog::spdlog
)
