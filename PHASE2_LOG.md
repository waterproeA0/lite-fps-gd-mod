# Historical Phase 2 engineering log

> This is a historical implementation log, not a final integration certification. A checked item may mean that a source file or scaffold was created; it does not prove that a renderer is connected to Geometry Dash or has passed device tests. For the actual 0.4.5 status, see `STABILITY_AUDIT_0.4.5.md` and `BUILD_STATUS_0.4.5.md`.

# Phase 2 — Bismuth Mobile GLES Backend

## Objetivo
Aislar y adaptar el backend de renderizado de Bismuth para Android OpenGL ES, eliminando dependencias Windows-only (WGL, OpenCL) y asegurando compatibilidad con diferentes niveles de GLES.

## Diagnóstico inicial

### Shaders Bismuth (desktop GLSL) → GLES ES

| Shader | Tipo | Problema GLES | Solución |
|--------|------|---------------|----------|
| `basic.vert` | Vertex | `layout(location=0)` OK para GLES 3.0+ | Mantener |
| `basic.frag` | Fragment | `out vec4 FragColor` OK para GLES 3.0+ | Mantener |
| `fullscreen.vert` | Vertex | `out vec2 t_texCoord` OK para GLES 3.0+ | Mantener |
| `objectDrawing.vert` | Vertex | `#extension GL_ARB_shading_language_include:require` + SSBO + compute | Reescribir para GLES 3.0 sin SSBO |
| `objectDrawing.frag` | Fragment | `in vec2 t_texCoord` OK para GLES 3.0+ | Mantener |
| `differenceMode.frag` | Fragment | Compatible con GLES 3.0 | Mantener |
| `overdrawView.frag` | Fragment | Compatible con GLES 3.0 | Mantener |
| `objectCulling.comp` | Compute | Requiere GLES 3.1+ | Guardar detrás de detección |

### Código Windows-only identificado

| Archivo | Símbolo | Línea | Acción |
|---------|---------|-------|--------|
| `src/gl.cpp` | `wglGetProcAddress()` | 15-16 | Reemplazar con dlopen/dlsym |
| `src/cl.cpp` | `LoadLibraryA("OpenCL.dll")` | 19 | Excluir de Android |
| `src/cl.cpp` | `wglGetCurrentContext()` | 141 | Excluir de Android |
| `src/cl.cpp` | `wglGetCurrentDC()` | 142 | Excluir de Android |
| `src/common.cpp` | `wglGetProcAddress("glObjectLabel")` | 50 | Reemplazar con eglGetProcAddress |
| `CMakeLists.txt` | `FetchContent(OpenCL-Headers)` | ~40 | Excluir de Android |
| `CMakeLists.txt` | `file(GLOB_RECURSE src/*.cpp)` | ~25 | Filtrar por plataforma |

## Trabajo realizado en Phase 2

### 1. Backend GLES (gl_android.cpp)
- ✅ Carga de funciones via dlopen/dlsym (libEGL.so)
- ✅ Detección de capacidades GLES (compute, SSBO, indirect draw)
- ✅ Gestión segura de buffers/texturas/shaders/programas
- ✅ Fallback para compute culling

### 2. Aislamiento de plataforma (platform.hpp)
- ✅ Macros LFB_PLATFORM_WINDOWS / LFB_PLATFORM_ANDROID
- ✅ Detección de GLES disponible
- ✅ Macros de capacidades (compute, SSBO, WGL, OpenCL)

### 3. Shaders GLES
- ⏳ Pendiente: Crear versiones GLES de objectDrawing.vert (sin SSBO)
- ⏳ Pendiente: Inlinear includes de GL_ARB_shading_language_include
- ⏳ Pendiente: Crear compute shader fallback

### 4. CMakeLists.txt
- ✅ Separación por plataforma (Windows vs Android)
- ✅ Exclusión de OpenCL en Android
- ✅ Inclusión condicional de fuentes Windows-only

### 5. Memory management
- ✅ SafePool template para reutilización de buffers
- ✅ MemoryPressure tracking basado en frame-time
- ✅ Sin métricas falsas de GPU/RAM

## Trabajo realizado en Phase 2 (continuación)

### 6. Trigger optimization stubs
- ✅ Todos los 16 triggers identificados con fallback documentado
- ✅ Move, Rotate, Scale, Pulse, Color, Alpha, Follow, Spawn, Stop, Toggle
- ✅ Camera triggers
- ✅ Area Move, Area Rotate, Area Scale, Area Fade, Area Tint
- ✅ Cada stub documenta: estrategia, invariantes, fallback
- ⚠️ Optimización real requiere auditoría de semántica GD 2.2091

### 7. Object batching (stub)
- ✅ Estructura de directorio creada
- ✅ Bismuth ObjectBatch/ObjectSorter identificados
- ⚠️ Integración con pipeline GLES pendiente de pruebas visuales

### 8. Shaders GLES
- ✅ 6 shaders GLES 3.0 creados en resources/shaders/gles/
- ✅ objectDrawing.vert reescrito sin SSBO (standard vertex attributes)
- ✅ differenceMode.frag, overdrawView.frag, basic.vert/frag, objectDrawing.frag
- ⚠️ Compute shader (objectCulling.comp) guardado para GLES 3.1+

### 9. Memory management
- ✅ SafePool template para reutilización de buffers
- ✅ MemoryPressure tracking basado en frame-time
- ✅ Sin métricas falsas de GPU/RAM

## Pendiente para Phase 2

- [x] Crear shaders GLES-compatibles en resources/shaders/gles/
- [ ] Implementar renderer GLES básico (sin compute) - Requiere pruebas visuales
- [ ] Añadir detección de capacidades en tiempo de ejecución - Parcialmente implementado
- [ ] Probar en dispositivo real (GLES 3.0 y 3.1+) - No disponible en entorno
- [ ] Documentar limitaciones de cada ruta - En progreso
- [ ] Integrar object batching con pipeline GLES - Pendiente de pruebas
- [ ] Implementar trigger optimizations con equivalencia verificada - Stubs con fallback

## Notas

- El modo inteligente usa frame-time como señal primaria (no métricas GPU/RAM inventadas)
- Los triggers están como stubs con fallback al comportamiento original
- No se garantiza un FPS específico
- Object batching de Bismuth requiere pruebas visuales frame-by-frame antes de activar

## Notas

- El modo inteligente usa frame-time como señal primaria (no métricas GPU/RAM inventadas)
- Los triggers están como stubs con fallback al comportamiento original
- No se garantiza un FPS específico


## 0.4.5 clarification

The GLES code in this repository is a capability/resource-helper scaffold, not an active replacement renderer. Object batching remains disabled. Runtime device testing is still required; the earlier Phase 2 checklist is not evidence of an integrated or measured renderer. See `STABILITY_AUDIT_0.4.5.md`.
