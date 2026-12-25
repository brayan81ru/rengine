#pragma once

#include <RealityEditor/Project/RenderSettingGroup.h>

#include <span>
#include <string_view>

namespace reality::editor
{

// Which r.* CVars a project chooses and how they are grouped. Only of what the engine does today: a ticket of the renderer
// that adds a CVar adds it here, to a group or to the internal ones.
//
//   Sun Shadows         r.Shadows.Enabled and .Filter, .CSM.*, .PCF.*, .PCSS.*; advanced: .Cache.*, .Bias.*
//   Local Shadows       r.Shadows.Local.*
//   Ray Tracing         r.RayTracing.Enabled, r.Shadows.RayTraced and its own
//   Lights              r.Lights.*, r.ForwardPlus.*
//   Environment         r.Environment.*
//   Geometry            r.Mesh.MaxErrorPixels, r.Meshlets.*, r.Culling.Frustum and .Occlusion
//   Textures            r.Textures.MaxAnisotropy
//   Image               r.Tonemap.*
//   Loading             r.Loading.UploadBudgetMB, r.RenderAssets.RetainedFrames
//
// Tables without state. Threads: any.
class RenderSettingGroups
{
public:
    RenderSettingGroups() = delete;

    static std::span<const RenderSettingGroup> GetAll() noexcept;

    // The r.* CVars that no group shows, on purpose: of the device, the memory and the development of the engine (r.Device.*,
    // r.RDG.*, r.Debug.View...), those of the editor (r.Outline.*, r.DebugDraw.*, r.OffscreenView.*) and those that another
    // section of the project settings has. Names, or prefixes that end with '.'.
    //
    // A test checks that every registered r.* CVar is either here or in one group, and only once.
    static std::span<const std::string_view> GetInternal() noexcept;
};

} // namespace reality::editor
