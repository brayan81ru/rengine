#include "GpuScene/SceneBufferIds.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityRenderCore/RDG/RdgPassBuilder.h>

namespace reality::renderer
{

void SceneBufferIds::DeclareReads(rendercore::RdgPassBuilder& pass, rendercore::RdgAccess access) const
{
    REALITY_ASSERT(IsValid());
    pass.Read(instances, access).Read(translations, access).Read(draws, access).Read(commandIndices, access)
        .Read(previousTransforms, access);
}

} // namespace reality::renderer
