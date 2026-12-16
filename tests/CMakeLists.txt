add_executable(di26_tests ServiceProviderTests.cpp)
target_link_libraries(di26_tests PRIVATE DI26::di26)
add_test(NAME di26.service_provider COMMAND di26_tests)
set_tests_properties(di26.service_provider PROPERTIES TIMEOUT 15)

function(di26_compile_failure_test name source diagnostic)
    set(target di26_${name})
    add_executable(${target} EXCLUDE_FROM_ALL ${source})
    target_link_libraries(${target} PRIVATE DI26::di26)
    if(ARGN)
        target_compile_definitions(${target} PRIVATE ${ARGN})
    endif()
    add_test(NAME di26.${name}
        COMMAND ${CMAKE_COMMAND} --build "${PROJECT_BINARY_DIR}" --config $<CONFIG> --target ${target})
    set_tests_properties(di26.${name} PROPERTIES
        PASS_REGULAR_EXPRESSION "${diagnostic}" RUN_SERIAL TRUE TIMEOUT 30)
endfunction()

di26_compile_failure_test(missing_registration MissingRegistration.cpp
    "Required service is not registered")
di26_compile_failure_test(missing_dependency InvalidServiceGraph.cpp
    "Required service is not registered" DI26_TEST_MISSING_DEPENDENCY)
di26_compile_failure_test(circular_dependency InvalidServiceGraph.cpp
    "Circular service dependency" DI26_TEST_CYCLE)
di26_compile_failure_test(scoped_dependency_in_singleton InvalidServiceGraph.cpp
    "Singleton service depends on a scoped service" DI26_TEST_SCOPE_INVERSION)
di26_compile_failure_test(invalid_constructor InvalidServiceGraph.cpp
    "Service constructor or factory does not match the declared dependencies" DI26_TEST_INVALID_CONSTRUCTOR)
di26_compile_failure_test(undeclared_factory_dependency InvalidServiceGraph.cpp
    "Factory dependency is not declared" DI26_TEST_UNDECLARED_FACTORY_DEPENDENCY)
