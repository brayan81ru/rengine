#pragma once

#include "Material/MaterialProgramId.h"

#include <RealityRenderCore/Shaders/PipelineStatus.h>
#include <RealityRenderCore/Shaders/PipelineUrgency.h>

namespace reality::renderer
{

struct MaterialProgram;

// A raster pass that draws meshes with the shaders of their materials: DeferredGeometry, ForwardPass, OutlinePass and
// ShadowDepthPass. It keeps its own pipelines for each program, because only it knows its state, layouts and formats.
//
// Ownership: SceneRenderer. It must outlive the MaterialPrograms where it is added.
// Threads: the Render Thread.
class IMaterialPass
{
public:
    virtual ~IMaterialPass() = default;

    // Requests the pipelines of a program, once for each one and with ids in order from 0. The entry points are those of
    // docs/architecture/materials.md. Without waiting.
    //
    // Nothing to do, and Ready, if the program can never be in this pass, such as in ForwardPass without
    // core::ShaderBaseDesc::m_canBlend.
    virtual void AddProgram(MaterialProgramId id, const MaterialProgram& program, rendercore::PipelineUrgency urgency) = 0;

    // Now it is more urgent. id: already added.
    virtual void RaiseProgram(MaterialProgramId id, rendercore::PipelineUrgency urgency) = 0;

    // Failed if one of its pipelines failed, Pending if one is, and otherwise Ready. id: already added. Without those that have
    // a mesh shader, which are the ones of the second function: the clusters have the index buffer until all are Ready.
    virtual rendercore::PipelineStatus GetProgramStatus(MaterialProgramId id) const = 0;
    virtual rendercore::PipelineStatus GetMeshletStatus(MaterialProgramId id) const = 0;
};

} // namespace reality::renderer
