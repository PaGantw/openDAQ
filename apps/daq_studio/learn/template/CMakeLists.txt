cmake_minimum_required(VERSION 3.24)
project(opendaq_example CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# openDAQ SDK: set CMAKE_PREFIX_PATH to the folder where the SDK is installed, e.g.
#   cmake -B build "-DCMAKE_PREFIX_PATH=C:/Program Files/openDAQ"
find_package(openDAQ REQUIRED)

add_executable(opendaq_example main.cpp utf8_console.cpp)
target_link_libraries(opendaq_example PRIVATE daq::opendaq)
if (MSVC)
    target_compile_options(opendaq_example PRIVATE /utf-8)
endif()
