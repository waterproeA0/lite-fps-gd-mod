#pragma once

// Platform detection for Lite FPS + Bismuth Mobile.
#if defined(_WIN32)
    #define LFB_PLATFORM_WINDOWS 1
    #define LFB_PLATFORM_ANDROID 0
#elif defined(__ANDROID__)
    #define LFB_PLATFORM_WINDOWS 0
    #define LFB_PLATFORM_ANDROID 1
#else
    #define LFB_PLATFORM_WINDOWS 0
    #define LFB_PLATFORM_ANDROID 0
#endif

#if LFB_PLATFORM_ANDROID
    #define LFB_GLES_AVAILABLE 1
    // Runtime GLES capabilities are detected in gl_android.cpp. This value is
    // only a conservative compile-time baseline, never a runtime capability.
    #define LFB_GLES_VERSION 30
    #define LFB_COMPUTE_SHADERS_AVAILABLE 0
    #define LFB_OPENCL_AVAILABLE 0
    #define LFB_WGL_AVAILABLE 0
#elif LFB_PLATFORM_WINDOWS
    #define LFB_GLES_AVAILABLE 0
    #define LFB_GLES_VERSION 0
    #define LFB_COMPUTE_SHADERS_AVAILABLE 0
    #define LFB_OPENCL_AVAILABLE 1
    #define LFB_WGL_AVAILABLE 1
#else
    #define LFB_GLES_AVAILABLE 0
    #define LFB_GLES_VERSION 0
    #define LFB_COMPUTE_SHADERS_AVAILABLE 0
    #define LFB_OPENCL_AVAILABLE 0
    #define LFB_WGL_AVAILABLE 0
#endif
