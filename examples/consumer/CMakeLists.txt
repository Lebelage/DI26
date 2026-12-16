cmake_minimum_required(VERSION 4.5)
project(DI26Consumer LANGUAGES CXX)

set(DI26_SOURCE_DIR "" CACHE PATH "Path to a DI26 source checkout")
if(DI26_SOURCE_DIR)
    add_subdirectory("${DI26_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/di26")
else()
    find_package(DI26 CONFIG REQUIRED)
endif()

add_executable(di26_consumer main.cpp)
set_target_properties(di26_consumer PROPERTIES CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES OFF)
target_link_libraries(di26_consumer PRIVATE DI26::di26)
