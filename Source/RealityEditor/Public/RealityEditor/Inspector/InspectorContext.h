#pragma once

#include <string_view>

namespace reality::engine
{
class LayerRegistry;
class TagNames;
}

namespace reality::editor
{

class IEditedScene;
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
};

} // namespace reality::editor
