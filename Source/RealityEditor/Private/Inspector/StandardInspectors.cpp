#include <RealityEditor/Inspector/StandardInspectors.h>

#include "../Project/RenderChoiceDrawer.h"
#include "TagComponentInspector.h"
#include "ValueDrawer.h"

#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityEditor/Inspector/CurveDrawer.h>
#include <RealityEditor/Inspector/GradientDrawer.h>
#include <RealityEditor/Inspector/InspectorRegistry.h>
#include <RealityEditor/Inspector/LightInspector.h>
#include <RealityEditor/Inspector/MeshComponentInspector.h>
#include <RealityEditor/Inspector/RotationDrawer.h>
#include <RealityEditor/Scene/LightPresetList.h>

#include <memory>

namespace reality::editor
{

void StandardInspectors::Register(InspectorRegistry& registry)
{
    using core::PropertyMetadata;
    for (const auto key : {PropertyMetadata::kColor, PropertyMetadata::kLayerMask, PropertyMetadata::kMultiline})
    {
        registry.AddDrawerForKey(key, std::make_unique<ValueDrawer>());
    }
    for (const char* const type : {"AssetId", "Tag", "EntityReference"})
    {
        registry.AddDrawerForType(type, std::make_unique<ValueDrawer>());
    }
    for (const char* const type : {"CurveFloat", "CurveVec2", "CurveVec3", "CurveVec4"})
    {
        registry.AddDrawerForType(type, std::make_unique<CurveDrawer>());
    }
    registry.AddDrawerForType("ColorGradient", std::make_unique<GradientDrawer>());
    registry.AddDrawerForKey(RenderChoiceDrawer::kKey, std::make_unique<RenderChoiceDrawer>());
    registry.AddDrawerForType("DQuat", std::make_unique<RotationDrawer>());
    // The array of tags must stay sorted and without repetitions.
    registry.AddInspector("TagComponent", std::make_unique<TagComponentInspector>());
    registry.AddInspector("DirectionalLightComponent",
                          std::make_unique<LightInspector>(LightPresetList::GetDirectional()));
    registry.AddInspector("PointLightComponent", std::make_unique<LightInspector>(LightPresetList::GetPoint()));
    registry.AddInspector("SpotLightComponent", std::make_unique<LightInspector>(LightPresetList::GetSpot()));
    registry.AddInspector("MeshComponent", std::make_unique<MeshComponentInspector>());

    registry.SetIcon("CameraComponent", editorui::Icon::Camera);
    registry.SetIcon("DirectionalLightComponent", editorui::Icon::Light);
    registry.SetIcon("PointLightComponent", editorui::Icon::Light);
    registry.SetIcon("SpotLightComponent", editorui::Icon::Light);
    registry.SetIcon("EnvironmentComponent", editorui::Icon::Environment);
    registry.SetIcon("MeshComponent", editorui::Icon::Mesh);
    registry.SetIcon("TagComponent", editorui::Icon::Layers);
}

} // namespace reality::editor
