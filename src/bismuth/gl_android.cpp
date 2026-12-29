// Bismuth Mobile — Android OpenGL ES capability scaffold.
// This file does not install a replacement renderer; it only reports safe
// runtime capabilities and provides guarded GL resource helpers.

#include "common/platform.hpp"

#if LFB_PLATFORM_ANDROID

#include <Geode/Geode.hpp>
#include <EGL/egl.h>
#include <android/log.h>
#include <dlfcn.h>
#include <cstdio>
#include <cstring>

#define LOG_TAG "LiteFPS-Bismuth"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)

namespace bismuth {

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

static GLESInfo g_glesInfo{};
static bool g_initialized = false;

static bool hasExtension(const char* extensions, const char* wanted) {
    if (!extensions || !wanted || !*wanted) return false;
    const size_t wantedLength = std::strlen(wanted);
    const char* cursor = extensions;
    while ((cursor = std::strstr(cursor, wanted)) != nullptr) {
        const bool leftBoundary = cursor == extensions || cursor[-1] == ' ';
        const char next = cursor[wantedLength];
        const bool rightBoundary = next == '\0' || next == ' ';
        if (leftBoundary && rightBoundary) return true;
        cursor += wantedLength;
    }
    return false;
}

void detectGLESCapabilities() {
    if (g_initialized) return;

    // glGetString is only valid with a current context. Do not cache an
    // all-false result if called too early during mod initialization.
    if (eglGetCurrentContext() == EGL_NO_CONTEXT) return;

    const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    if (!version) return;

    const char* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const char* vendor = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
    const char* extensions = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));

    int major = 0;
    int minor = 0;
    if (std::sscanf(version, "OpenGL ES %d.%d", &major, &minor) != 2) {
        LOGW("Could not parse GLES version: %s", version);
        return;
    }

    g_glesInfo.major = major;
    g_glesInfo.minor = minor;
    g_glesInfo.renderer = renderer;
    g_glesInfo.vendor = vendor;

    const bool atLeast31 = major > 3 || (major == 3 && minor >= 1);
    g_glesInfo.hasComputeShaders = atLeast31;
    g_glesInfo.hasSSBO = atLeast31;
    // Indirect drawing is extension-dependent; do not infer it from GLES 3.1.
    g_glesInfo.hasIndirectDraw =
        hasExtension(extensions, "GL_EXT_draw_indirect") ||
        hasExtension(extensions, "GL_EXT_multi_draw_indirect");
    g_glesInfo.hasTextureCompression =
        hasExtension(extensions, "GL_KHR_texture_compression_astc_ldr") ||
        hasExtension(extensions, "GL_EXT_texture_compression_s3tc") ||
        hasExtension(extensions, "GL_OES_compressed_ETC2_RGB8_texture");

    g_initialized = true;
    LOGI("GLES %d.%d | renderer=%s | vendor=%s | compute=%d | ssbo=%d | indirect=%d",
         major, minor, renderer ? renderer : "unknown", vendor ? vendor : "unknown",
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

void* getProcAddress(const char* name) {
    if (!name || !*name) return nullptr;

    using EglGetProcAddressFn = __eglMustCastToProperFunctionPointerType (*)(const char*);
    static void* eglHandle = nullptr; // Keep libEGL loaded while the pointer is used.
    static EglGetProcAddressFn eglGetProcAddressFn = nullptr;
    static bool attemptedLoad = false;

    if (!attemptedLoad) {
        attemptedLoad = true;
        eglHandle = dlopen("libEGL.so", RTLD_NOW);
        if (eglHandle) {
            eglGetProcAddressFn = reinterpret_cast<EglGetProcAddressFn>(
                dlsym(eglHandle, "eglGetProcAddress")
            );
        }
    }

    if (!eglGetProcAddressFn) return nullptr;
    return reinterpret_cast<void*>(eglGetProcAddressFn(name));
}

void safeDeleteBuffer(GLuint& buffer) {
    if (buffer != 0 && eglGetCurrentContext() != EGL_NO_CONTEXT) {
        glDeleteBuffers(1, &buffer);
        buffer = 0;
    }
}

void safeDeleteTexture(GLuint& texture) {
    if (texture != 0 && eglGetCurrentContext() != EGL_NO_CONTEXT) {
        glDeleteTextures(1, &texture);
        texture = 0;
    }
}

void safeDeleteShader(GLuint& shader) {
    if (shader != 0 && eglGetCurrentContext() != EGL_NO_CONTEXT) {
        glDeleteShader(shader);
        shader = 0;
    }
}

void safeDeleteProgram(GLuint& program) {
    if (program != 0 && eglGetCurrentContext() != EGL_NO_CONTEXT) {
        glDeleteProgram(program);
        program = 0;
    }
}

bool canUseComputeCulling() {
    return hasComputeShaders();
}

} // namespace bismuth

#endif // LFB_PLATFORM_ANDROID
