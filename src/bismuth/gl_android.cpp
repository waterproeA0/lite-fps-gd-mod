// Bismuth Mobile — OpenGL ES backend for Android
// Replaces WGL-based function loading with GLES equivalents

#include "common/platform.hpp"

#if LFB_PLATFORM_ANDROID

#include <Geode/Geode.hpp>
#include <EGL/egl.h>
#include <android/log.h>
#include <dlfcn.h>

#define LOG_TAG "LiteFPS-Bismuth"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace bismuth {

// GLES capability detection
struct GLESInfo {
    int major = 0;
    int minor = 0;
    bool hasComputeShaders = false;
    bool hasSSBO = false;
    bool hasIndirectDraw = false;
    bool hasTextureCompression = false;
    const char* renderer = nullptr;
    const char* vendor = nullptr;
};

static GLESInfo g_glesInfo = {};
static bool g_initialized = false;

void detectGLESCapabilities() {
    if (g_initialized) return;

    const char* version = (const char*)glGetString(GL_VERSION);
    const char* renderer = (const char*)glGetString(GL_RENDERER);
    const char* vendor = (const char*)glGetString(GL_VENDOR);

    LOGI("GLES Version: %s", version ? version : "unknown");
    LOGI("GLES Renderer: %s", renderer ? renderer : "unknown");
    LOGI("GLES Vendor: %s", vendor ? vendor : "unknown");

    g_glesInfo.renderer = renderer;
    g_glesInfo.vendor = vendor;

    // Parse version
    if (version) {
        sscanf(version, "OpenGL ES %d.%d", &g_glesInfo.major, &g_glesInfo.minor);
    }

    // Detect extensions
    // GL_ARB_compute_shader / GL_ES_VERSION_3_1
    if (g_glesInfo.major >= 3 && g_glesInfo.minor >= 1) {
        g_glesInfo.hasComputeShaders = true;
        g_glesInfo.hasSSBO = true;
    }

    // Indirect draw
    // Check for GL_ARB_draw_indirect or GLES 3.1
    if (g_glesInfo.major >= 3 && g_glesInfo.minor >= 1) {
        g_glesInfo.hasIndirectDraw = true;
    }

    g_initialized = true;

    LOGI("GLES Capabilities: compute=%d, ssbo=%d, indirect=%d",
         g_glesInfo.hasComputeShaders, g_glesInfo.hasSSBO, g_glesInfo.hasIndirectDraw);
}

const GLESInfo& getGLESInfo() {
    if (!g_initialized) detectGLESCapabilities();
    return g_glesInfo;
}

bool hasComputeShaders() {
    if (!g_initialized) detectGLESCapabilities();
    return g_glesInfo.hasComputeShaders;
}

// Safe function loading (no WGL needed on GLES)
void* getProcAddress(const char* name) {
    // On Android GLES, eglGetProcAddress is not directly linkable.
    // Use dlopen/dlsym to load it from libEGL.so at runtime.
    // If unavailable, return nullptr (fallback to core functions).
    static void* (*eglGetProcAddressPtr)(const char*) = nullptr;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        void* handle = dlopen("libEGL.so", RTLD_LAZY | RTLD_NOLOAD);
        if (handle) {
            eglGetProcAddressPtr = (void* (*)(const char*))dlsym(handle, "eglGetProcAddress");
        }
    }
    if (eglGetProcAddressPtr) {
        void* ptr = eglGetProcAddressPtr(name);
        if (ptr) return ptr;
    }
    LOGW("Function not found: %s", name);
    return nullptr;
}

// Safe buffer management
void safeDeleteBuffer(GLuint& buffer) {
    if (buffer != 0) {
        glDeleteBuffers(1, &buffer);
        buffer = 0;
    }
}

void safeDeleteTexture(GLuint& texture) {
    if (texture != 0) {
        glDeleteTextures(1, &texture);
        texture = 0;
    }
}

void safeDeleteShader(GLuint& shader) {
    if (shader != 0) {
        glDeleteShader(shader);
        shader = 0;
    }
}

void safeDeleteProgram(GLuint& program) {
    if (program != 0) {
        glDeleteProgram(program);
        program = 0;
    }
}

// Fallback for compute-based culling when not available
bool canUseComputeCulling() {
    return hasComputeShaders();
}

} // namespace bismuth

#endif // LFB_PLATFORM_ANDROID
