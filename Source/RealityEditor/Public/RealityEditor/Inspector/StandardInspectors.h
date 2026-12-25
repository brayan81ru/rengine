#pragma once

namespace reality::editor
{

class InspectorRegistry;

// The drawers and the icons that the engine brings: color, layer mask, long text, rotation, and the types "AssetId", "Tag"
// and "EntityReference".
//
// An AssetId is a field with its logical path, such as "Props/Crate.rmesh", from which AssetId::FromPath gives the id. Of an
// id that was already there only the number is known, until the catalog of Ticket E.16; it is shown and never erased.
//
// Stateless. Threads: the Game Thread.
class StandardInspectors
{
public:
    StandardInspectors() = delete;

    static void Register(InspectorRegistry& registry);
};

} // namespace reality::editor
