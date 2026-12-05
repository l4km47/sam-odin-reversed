cmake_minimum_required(VERSION 3.20)
project(Odin3 LANGUAGES CXX RC)

if(NOT WIN32)
    message(FATAL_ERROR "sam-odin currently targets Windows (Win32 serial transport and MFC UI).")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(CTest)

find_package(ZLIB REQUIRED)
find_package(lz4 CONFIG REQUIRED)
find_package(cryptopp CONFIG REQUIRED)

add_subdirectory(src/core)
add_subdirectory(src/app)

if(BUILD_TESTING)
    find_package(GTest CONFIG REQUIRED)
    add_subdirectory(tests)
endif()
