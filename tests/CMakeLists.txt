# Set coverage build options
if(coverage)
    if(NOT tests)
        message(FATAL_ERROR "Coverage requires tests to be enabled")
    endif()
    get_property(is_multiconfig GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(NOT is_multiconfig AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
        message(
            WARNING
            "Code coverage results with an optimised (non-Debug) build may be misleading"
        )
    endif()
    target_enable_coverage(clio_options INTERFACE)
endif()

if(tests OR integration_tests)
    add_subdirectory(common)
endif()

if(tests)
    add_subdirectory(unit)
endif()

if(integration_tests)
    add_subdirectory(integration)
endif()
