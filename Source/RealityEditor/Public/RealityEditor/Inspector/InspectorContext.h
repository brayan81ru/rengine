#pragma once

#include <string_view>

namespace reality::engine
{
class LayerRegistry;
class TagNames;
}

namespace reality::editor
{

class AssetPicker;
class IEditedScene;
class IPropertyOverrides;
class InspectorRegistry;
class PropertyEditSession;

// What the drawers and the inspectors of components receive. Valid only during the call.
struct InspectorContext
{
    const InspectorRegistry& registry;
    PropertyEditSession& session; // To write.
    IEditedScene* scene = nullptr; // Null in an inspector that is not of a scene.
    const engine::LayerRegistry* layers = nullptr; // May be null: then, the numbers.
    engine::TagNames* tags = nullptr; // May be null: then, the hashes.
    std::string_view filter{}; // What the user searches. Empty: everything.
    IPropertyOverrides* overrides = nullptr; // Null: the values are not inherited (Ticket E.26e).
    AssetPicker* assets = nullptr; // Null: without a catalog, the logical path is typed.
};

} // namespace reality::editor
