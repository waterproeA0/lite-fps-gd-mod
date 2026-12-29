#pragma once

// Platform detection for Lite FPS + Bismuth Mobile.
#if defined(__APPLE__)
    #include <TargetConditionals.h>
    #if TARGET_OS_IPHONE
        #define LFB_PLATFORM_IOS 1
        #define LFB_PLATFORM_MACOS 0
    #elif TARGET_OS_OSX
        #define LFB_PLATFORM_IOS 0
        #define LFB_PLATFORM_MACOS 1
    #else
        #define LFB_PLATFORM_IOS 0
        #define LFB_PLATFORM_MACOS 0
    #endif
#else
    #define LFB_PLATFORM_IOS 0
    #define LFB_PLATFORM_MACOS 0
#endif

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
    #define LFB_APPLE_RENDERER_AVAILABLE 0
    #define LFB_GLES_AVAILABLE 1
    #define LFB_GLES_VERSION 30
    #define LFB_COMPUTE_SHADERS_AVAILABLE 0
    #define LFB_OPENCL_AVAILABLE 0
    #define LFB_WGL_AVAILABLE 0
#elif LFB_PLATFORM_WINDOWS
    #define LFB_APPLE_RENDERER_AVAILABLE 0
    #define LFB_GLES_AVAILABLE 0
    #define LFB_GLES_VERSION 0
    #define LFB_COMPUTE_SHADERS_AVAILABLE 0
    #define LFB_OPENCL_AVAILABLE 1
    #define LFB_WGL_AVAILABLE 1
#else
    // Apple targets currently build the shared mod code only. Do not advertise
    // a custom GL/GLES backend until context ownership and resource lifetime
    // are implemented and validated per platform.
    #define LFB_APPLE_RENDERER_AVAILABLE 0
    #define LFB_GLES_AVAILABLE 0
    #define LFB_GLES_VERSION 0
    #define LFB_COMPUTE_SHADERS_AVAILABLE 0
    #define LFB_OPENCL_AVAILABLE 0
    #define LFB_WGL_AVAILABLE 0
#endif
