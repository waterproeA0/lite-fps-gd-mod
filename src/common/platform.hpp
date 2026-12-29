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
    #include <GLES3/gl3.h>
    #include <GLES3/gl3ext.h>
    #define LFB_GLES_AVAILABLE 1
#else
    #define LFB_GLES_AVAILABLE 0
#endif

// OpenGL ES version detection
#if LFB_GLES_AVAILABLE
    #if defined(GL_VERSION_3_2)
        #define LFB_GLES_VERSION 32
    #elif defined(GL_VERSION_3_1)
        #define LFB_GLES_VERSION 31
    #elif defined(GL_VERSION_3_0)
        #define LFB_GLES_VERSION 30
    #else
        #define LFB_GLES_VERSION 20
    #endif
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
