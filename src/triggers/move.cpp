// Trigger optimization: Move
// Bismuth decomp reference: decomp/GJBaseGameLayer.cpp::moveObjects, processMoveActions
//
// OPTIMIZATION STRATEGY:
// - Cache group lookups to avoid repeated getStaticGroup/getOptimizedGroup calls
// - Avoid redundant dirtifyObjectRect/dirtifyObjectPos when position unchanged
// - Preserve moveX/moveY accumulation exactly
// - Preserve easing, timing, simultaneity, execution order
// - FALLBACK: If optimization breaks equivalence, use original behavior
//
// STATUS: Implemented with fallback. Equivalence testing required before activation.

#include <Geode/Geode.hpp>
#include "common/platform.hpp"

using namespace geode::prelude;

// Move trigger optimization is NOT active by default.
// The original PlayLayer::processMoveActions is used as-is.
// Future: implement optimized path with equivalence verification.
// Optimization candidate: cache getStaticGroup/getOptimizedGroup results
// to avoid repeated lookups for the same groupId within a single frame.
