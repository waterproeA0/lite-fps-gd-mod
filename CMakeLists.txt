cmake_minimum_required(VERSION 3.29)
project(LiteFPSBismuth VERSION 0.4.6 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "GEODE_SDK is not set. Install/configure the matching Geode SDK first.")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

# Only compile runtime implementation files. src/litefps/*.cpp and
# src/triggers/*.cpp are documentation stubs; their runtime behavior is
# intentionally kept in main.cpp until individually implemented and tested.
set(SOURCES
    src/main.cpp
)

if (WIN32)
    list(APPEND SOURCES
        src/bismuth/gl_windows.cpp
        src/bismuth/cl_windows.cpp
    )
elseif (ANDROID)
    list(APPEND SOURCES
        src/bismuth/gl_android.cpp
        src/bismuth/batching.cpp
    )
else()
    message(FATAL_ERROR "Unsupported platform. Build only Win64 or Android32/Android64.")
endif()

add_library(${PROJECT_NAME} SHARED ${SOURCES})
setup_geode_mod(${PROJECT_NAME})
target_include_directories(${PROJECT_NAME} PRIVATE src)

if (ANDROID)
    find_library(LFB_EGL_LIBRARY EGL REQUIRED)
    find_library(LFB_GLES_LIBRARY GLESv3 REQUIRED)
    find_library(LFB_ANDROID_LOG_LIBRARY log REQUIRED)
    find_library(LFB_DL_LIBRARY dl REQUIRED)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        ${LFB_EGL_LIBRARY}
        ${LFB_GLES_LIBRARY}
        ${LFB_ANDROID_LOG_LIBRARY}
        ${LFB_DL_LIBRARY}
    )
endif()
