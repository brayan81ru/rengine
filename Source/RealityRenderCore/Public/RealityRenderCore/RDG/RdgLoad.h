#pragma once

#include <cstdint>

namespace reality::rendercore
{

// What a write does with the previous contents of the subresources, or of the buffer, it declares. Culling
// depends on it: only Keep makes the pass depend on whoever wrote them before.
enum class RdgLoad : std::uint8_t
{
    // The previous contents matter: blending, depth test, partial writes. They must exist: in a transient
    // resource, an earlier pass must have written them (asserted).
    Keep,
    // Attachments only. The graph clears them before the pass. NVRHI always loads attachments, so it is a
    // separate clear command and not a load operation: to cover the whole target, Discard is cheaper.
    Clear,
    // The previous contents do not matter. The pass must write everything it declares: the rest is
    // undefined, and with aliasing it is data of other resources.
    Discard
};

} // namespace reality::rendercore
