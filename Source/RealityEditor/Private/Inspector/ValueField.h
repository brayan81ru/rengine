#pragma once

#include <RealityCore/Reflection/Metadata.h>
#include <RealityEditorUI/Widgets/EditResult.h>

#include <cstdint>

namespace reality::core
{
struct TypeInfo;
}

namespace reality::editor
{

struct InspectorContext;

// The field of a value known only through its reflection: the numbers, texts, enums, vectors, colors, layer masks,
// assets, tags and references of the automatic inspector, also of the elements of its arrays.
//
// It only changes value, a copy; the caller writes it with the EditResult. The id "##Value" must be free.
//
// Threads: the Game Thread, during a frame of Dear ImGui.
class ValueField
{
public:
    ValueField() = delete;

    // Whether the type, a Struct, has a field of its own instead of being a branch.
    static bool IsLeafStruct(const core::TypeInfo& type) noexcept;

    static editorui::EditResult Draw(const InspectorContext& context, const core::TypeInfo& type,
                                     const core::Metadata& metadata, void* value, std::uint8_t mixedComponents);
};

} // namespace reality::editor
