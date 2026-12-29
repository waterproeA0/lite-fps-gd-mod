cmake_minimum_required(VERSION 3.29)
project(LiteFPSBismuth VERSION 0.4.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "GEODE_SDK is not set. Install/configure the matching Geode SDK first.")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

# Main source files
set(SOURCES
    src/main.cpp
    src/common/platform.cpp
    src/common/memory.cpp
)

# Lite FPS optimization modules
file(GLOB LITEFPS_SOURCES CONFIGURE_DEPENDS src/litefps/*.cpp)
list(APPEND SOURCES ${LITEFPS_SOURCES})

# Bismuth Mobile backend
if (WIN32)
    list(APPEND SOURCES
        src/bismuth/gl_windows.cpp
        src/bismuth/cl_windows.cpp
    )
else()
    list(APPEND SOURCES
        src/bismuth/gl_android.cpp
        src/bismuth/batching.cpp
    )
endif()

# Trigger optimization modules (stubs with fallback)
file(GLOB TRIGGER_SOURCES CONFIGURE_DEPENDS src/triggers/*.cpp)
list(APPEND SOURCES ${TRIGGER_SOURCES})

add_library(${PROJECT_NAME} SHARED ${SOURCES})
setup_geode_mod(${PROJECT_NAME})

target_include_directories(${PROJECT_NAME} PRIVATE src)
