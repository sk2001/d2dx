# Host tool that compresses the built-in resolution mod for the resources of D2DX.
cmake_minimum_required(VERSION 3.20)
project(pack-lzma LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(pack-lzma main.cpp)
target_include_directories(pack-lzma PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/pocketlzma")
