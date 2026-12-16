cmake_minimum_required(VERSION 4.5)
project(DI26 LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
find_package(Threads REQUIRED)

add_library(di26 INTERFACE)
add_library(DI26::di26 ALIAS di26)
target_compile_features(di26 INTERFACE cxx_std_26)
target_link_libraries(di26 INTERFACE Threads::Threads)
target_include_directories(di26 INTERFACE "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
target_sources(di26 INTERFACE
    FILE_SET HEADERS
    BASE_DIRS include
    FILES
        include/di26/di26.hpp
        include/di26/ServiceProvider.hpp
        include/di26/detail/Registration.hpp
        include/di26/detail/ServiceGraph.hpp)

set(di26_package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/DI26")
configure_package_config_file(cmake/DI26Config.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/DI26Config.cmake"
    INSTALL_DESTINATION "${di26_package_dir}")
install(TARGETS di26 EXPORT DI26Targets FILE_SET HEADERS DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(EXPORT DI26Targets NAMESPACE DI26:: DESTINATION "${di26_package_dir}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/DI26Config.cmake" DESTINATION "${di26_package_dir}")

option(DI26_BUILD_EXAMPLES "Build DI26 examples" ${PROJECT_IS_TOP_LEVEL})
if(DI26_BUILD_EXAMPLES)
    add_executable(di26_example examples/worker.cpp)
    target_link_libraries(di26_example PRIVATE DI26::di26)
    add_executable(di26_scoped_example examples/scoped.cpp)
    target_link_libraries(di26_scoped_example PRIVATE DI26::di26)
endif()

if(PROJECT_IS_TOP_LEVEL)
    add_subdirectory(benchmarks)
    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(tests)
    endif()
endif()
