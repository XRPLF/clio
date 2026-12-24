if(tests OR integration_tests)
    add_subdirectory(common)
endif()

if(tests)
    add_subdirectory(unit)
endif()

if(integration_tests)
    add_subdirectory(integration)
endif()
