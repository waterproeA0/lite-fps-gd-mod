// Bismuth Mobile — Object batching (stub)
// Extracted from Bismuth src/renderer/ObjectBatch.cpp, ObjectBatchNode.cpp, ObjectSorter.cpp
//
// STATUS: Stub with fallback. Integration with GLES pipeline pending visual testing.
//
// Bismuth's object batching:
// - Groups sprites by texture/sprite sheet
// - Sorts by z-order and blend mode
// - Uses SSBO for vertex data (requires GLES 3.1+)
// - Falls back to standard draw calls on GLES 3.0
//
// For Android GLES 3.0:
// - Use standard GL draw calls (glDrawArrays, glDrawElements)
// - No SSBO support, use VBO/VAO instead
// - Fallback to original rendering if batching breaks visuals

#include <Geode/Geode.hpp>
#include "common/platform.hpp"

using namespace geode::prelude;

namespace bismuth {

bool canUseObjectBatching() {
    // Object batching requires at least GLES 3.0
    // SSBO-based batching requires GLES 3.1+
    return true; // Basic batching available on GLES 3.0
}

bool canUseSSBOBatching() {
    #if LFB_GLES_VERSION >= 31
        return true;
    #else
        return false;
    #endif
}

} // namespace bismuth
