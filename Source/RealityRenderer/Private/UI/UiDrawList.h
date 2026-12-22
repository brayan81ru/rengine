#pragma once

#include "ShaderTypes/UiQuadData.h"
#include "UI/UiBatch.h"

#include <span>
#include <vector>

namespace reality::renderer
{

class TextureResources;
struct UiProxy;

// The quads of a frame as the GPU reads them, and how many draws they need. Only the CPU.
//
// Textures, clips, filters and colors are data of each quad, and the textures are bindless: only a change of
// UiQuadKind starts another batch. The order is never changed, because it is the one of painting.
//
// Ownership: SceneRenderer, which reuses it: after the first frames it allocates nothing.
// Threads: the Render Thread.
class UiDrawList
{
public:
    // Replaces everything. Leaves out the quads that cannot be seen: without size or opacity, or whose clip leaves
    // nothing; those with something that is not finite; those whose texture is missing or is not 2D; and text without
    // texture. A clip that only touches is empty.
    void Build(const UiProxy& ui, const TextureResources& textures);

    // Valid until the next Build.
    std::span<const UiQuadData> GetQuads() const noexcept { return m_quads; }
    std::span<const UiBatch> GetBatches() const noexcept { return m_batches; }

private:
    std::vector<UiQuadData> m_quads;
    std::vector<UiBatch> m_batches;
};

} // namespace reality::renderer
