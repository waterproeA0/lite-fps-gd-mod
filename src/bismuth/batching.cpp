// Bismuth Mobile — batching capability scaffold.
//
// IMPORTANT: This project does not yet replace Geometry Dash's renderer.
// Returning true here would falsely advertise a batching path that is not
// implemented or visually validated. Keep the feature disabled until a real
// GLES renderer, state restoration, ordering and blend-equivalence tests exist.

#include <Geode/Geode.hpp>
#include "common/platform.hpp"

namespace bismuth {

bool canUseObjectBatching() {
    return false;
}

bool canUseSSBOBatching() {
    return false;
}

} // namespace bismuth
