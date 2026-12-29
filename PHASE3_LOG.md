# Phase 3 — Trigger Optimization Audit

## Objetivo
Auditar e implementar optimizaciones de triggers por familia, manteniendo semántica exacta.

## Estado de cada familia de triggers

| Familia | Estado | Optimización | Fallback |
|---------|--------|--------------|----------|
| Move | Stub | Pendiente | ✅ Original |
| Rotate | Stub | Pendiente | ✅ Original |
| Scale | Stub | Pendiente | ✅ Original |
| Pulse | Stub | Pendiente | ✅ Original |
| Color | Stub | Pendiente | ✅ Original |
| Alpha | Stub | Pendiente | ✅ Original |
| Follow | Stub | Pendiente | ✅ Original |
| Spawn | Stub | Pendiente | ✅ Original |
| Stop | Stub | Pendiente | ✅ Original |
| Toggle | Stub | Pendiente | ✅ Original |
| Camera | Stub | Pendiente | ✅ Original |
| Area Move | Stub | Pendiente | ✅ Original |
| Area Rotate | Stub | Pendiente | ✅ Original |
| Area Scale | Stub | Pendiente | ✅ Original |
| Area Fade | Stub | Pendiente | ✅ Original |
| Area Tint | Stub | Pendiente | ✅ Original |

## Hallazgos de la auditoría

### Bismuth decomp code
- `decomp/GJBaseGameLayer.cpp` contiene implementaciones de `moveObjects`, `processMoveActions`, `processRotationActions`
- `decomp/GJEffectManager.cpp` contiene procesamiento de efectos
- El código usa estructuras internas (`m_effectManager`, `m_unkMap5c8`, `m_unkVector5b0`, etc.) no disponibles vía Geode API pública

### Limitaciones identificadas
1. **Estructuras internas**: Los triggers de GD 2.2091 usan estructuras internas no expuestas por Geode 6.x
2. **Hooks disponibles**: Geode proporciona `$modify` para PlayLayer y GJBaseGameLayer, pero no para todas las funciones internas
3. **Equivalencia**: Sin acceso a las estructuras internas, no se puede verificar que una optimización preserve el comportamiento exacto
4. **Fallback**: Todos los triggers usan el comportamiento original como fallback

### Estrategia de optimización futura
1. **Profiling primero**: Medir el coste real de cada trigger antes de optimizar
2. **Optimización conservadora**: Solo optimizar donde se puede verificar equivalencia
3. **Caching de lookups**: Cachear resultados de getStaticGroup/getOptimizedGroup por frame
4. **Evitar dirtify redundante**: Solo dirtify cuando la posición realmente cambia
5. **No saltar cálculos**: Nunca omitir cálculos de triggers para ganar FPS

### Pruebas de equivalencia (pendientes)
- [ ] Capturar frame-by-frame de niveles de referencia
- [ ] Comparar estado final de objetos después de triggers
- [ ] Verificar timing y easing exactos
- [ ] Probar triggers simultáneos
- [ ] Probar en editor y práctica

## Conclusión
La optimización de triggers requiere acceso a las estructuras internas de GD 2.2091 que no están disponibles vía Geode 6.x. Se recomienda:
1. Usar Geode's `$modify` para interceptar funciones públicas
2. Implementar caching conservador (solo lookups, no cálculos)
3. Verificar equivalencia con pruebas frame-by-frame
4. Mantener fallback al comportamiento original en todos los casos

No se activará ninguna optimización de trigger hasta que se verifique equivalencia.
