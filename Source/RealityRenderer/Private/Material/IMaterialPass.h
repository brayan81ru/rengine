#pragma once

#include "Material/MaterialProgramId.h"

#include <RealityRenderCore/Shaders/PipelineStatus.h>

namespace reality::renderer
{

struct MaterialProgram;

// A raster pass that draws meshes with the shaders of their materials: DeferredGeometry, ForwardPass, OutlinePass and,
// later, shadows. It keeps its own pipelines for each program, because only it knows its state, layouts and formats.
//
// Ownership: SceneRenderer. It must outlive the MaterialPrograms where it is added.
// Threads: the Render Thread.
class IMaterialPass
{
public:
    virtual ~IMaterialPass() = default;

    // Requests the pipelines of a program, once for each one and with ids in order from 0. The entry points are those of
    // docs/architecture/materials.md. isBlocking: with RequestNow, for what the first frame needs.
    //
    // Nothing to do, and Ready, if the program can never be in this pass, such as in ForwardPass without
    // core::ShaderBaseDesc::m_canBlend.
    virtual void AddProgram(MaterialProgramId id, const MaterialProgram& program, bool isBlocking) = 0;

    // Failed if one of its pipelines failed, Pending if one is, and otherwise Ready. id: already added.
    virtual rendercore::PipelineStatus GetProgramStatus(MaterialProgramId id) const = 0;
};

} // namespace reality::renderer
