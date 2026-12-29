#pragma once

// Platform detection for Lite FPS + Bismuth Mobile
#ifdef _WIN32
    #define LFB_PLATFORM_WINDOWS 1
    #define LFB_PLATFORM_ANDROID 0
#else
    #define LFB_PLATFORM_WINDOWS 0
    #define LFB_PLATFORM_ANDROID 1
#endif

// Android GLES detection
#if LFB_PLATFORM_ANDROID
    // Do NOT include GLES3/gl3.h here - Geode already provides GL headers
    // Use forward declarations and runtime detection instead
    #define LFB_GLES_AVAILABLE 1
#else
    #define LFB_GLES_AVAILABLE 0
#endif

// OpenGL ES version detection (runtime, not compile-time)
#if LFB_GLES_AVAILABLE
    #define LFB_GLES_VERSION 30  // Default to 3.0, updated at runtime
#else
    #define LFB_GLES_VERSION 0
#endif

// Compute shader support (GLES 3.1+)
#if LFB_GLES_VERSION >= 31
    #define LFB_COMPUTE_SHADERS_AVAILABLE 1
#else
    #define LFB_COMPUTE_SHADERS_AVAILABLE 0
#endif

// OpenCL support (Windows only)
#if LFB_PLATFORM_WINDOWS
    #define LFB_OPENCL_AVAILABLE 1
#else
    #define LFB_OPENCL_AVAILABLE 0
#endif

// WGL support (Windows only)
#if LFB_PLATFORM_WINDOWS
    #define LFB_WGL_AVAILABLE 1
#else
    #define LFB_WGL_AVAILABLE 0
#endif
