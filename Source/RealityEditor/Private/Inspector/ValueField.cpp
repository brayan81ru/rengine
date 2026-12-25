#include "ValueField.h"

#include "MetadataReader.h"

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/Glm.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityEditor/Assets/AssetPicker.h>
#include <RealityEditor/Assets/AssetPresentation.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Scene/EntityAppearance.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditorUI/Widgets/CheckboxField.h>
#include <RealityEditorUI/Widgets/ColorField.h>
#include <RealityEditorUI/Widgets/ComboField.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/NumericField.h>
#include <RealityEditorUI/Widgets/TextField.h>
#include <RealityEditorUI/Widgets/VectorField.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/EntityReference.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Transform/LayerRegistry.h>
#include <RealityEngine/Transform/TagNames.h>

#include <imgui.h>

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <limits>
#include <numbers>
#include <string>
#include <vector>

namespace reality::editor
{
namespace
{

using core::PropertyMetadata;
using editorui::EditResult;

// An edit of a single click.
EditResult Once() noexcept
{
    return {.started = true, .changed = true, .finished = true, .changedComponents = 0xFF};
}

template <class T>
editorui::NumericFieldDesc<T> MakeDesc(const core::Metadata& metadata, double factor)
{
    editorui::NumericFieldDesc<T> desc;
    const auto limit = [factor](double value) {
        const double scaled = value * factor;
        if (scaled <= static_cast<double>(std::numeric_limits<T>::lowest()))
        {
            return std::numeric_limits<T>::lowest();
        }
        return scaled >= static_cast<double>(std::numeric_limits<T>::max()) ? std::numeric_limits<T>::max()
                                                                            : static_cast<T>(scaled);
    };
    if (metadata.contains(PropertyMetadata::kMin))
    {
        desc.minimum = limit(MetadataReader::GetNumber(metadata, PropertyMetadata::kMin, 0.0));
    }
    if (metadata.contains(PropertyMetadata::kMax))
    {
        desc.maximum = limit(MetadataReader::GetNumber(metadata, PropertyMetadata::kMax, 0.0));
    }
    if (metadata.contains(PropertyMetadata::kSoftMin) && metadata.contains(PropertyMetadata::kSoftMax))
    {
        desc.softMinimum = limit(MetadataReader::GetNumber(metadata, PropertyMetadata::kSoftMin, 0.0));
        desc.softMaximum = limit(MetadataReader::GetNumber(metadata, PropertyMetadata::kSoftMax, 0.0));
        desc.isLogarithmic = MetadataReader::GetFlag(metadata, PropertyMetadata::kLogarithmic);
    }
    desc.step = static_cast<float>(MetadataReader::GetNumber(metadata, PropertyMetadata::kStep, 0.0));
    desc.unit = MetadataReader::GetText(metadata, PropertyMetadata::kUnit);
    return desc;
}

template <class T>
EditResult Number(const core::Metadata& metadata, void* value, bool isMixed)
{
    T& number = *static_cast<T*>(value);
    if constexpr (std::is_floating_point_v<T>)
    {
        if (MetadataReader::GetFlag(metadata, PropertyMetadata::kRadians))
        {
            constexpr double kDegrees = 180.0 / std::numbers::pi;
            T shown = static_cast<T>(static_cast<double>(number) * kDegrees);
            auto desc = MakeDesc<T>(metadata, kDegrees);
            desc.unit = "\xC2\xB0";
            const EditResult result = editorui::NumericField("##Value", shown, desc, isMixed);
            if (result.changed)
            {
                number = static_cast<T>(static_cast<double>(shown) / kDegrees);
            }
            return result;
        }
    }
    return editorui::NumericField("##Value", number, MakeDesc<T>(metadata, 1.0), isMixed);
}

template <glm::length_t Size, class T>
EditResult VectorOf(const core::Metadata& metadata, void* value, std::uint8_t mixed)
{
    auto desc = MakeDesc<T>(metadata, 1.0);
    desc.unit = nullptr; // No room for it in each number; the tooltip of the property explains it.
    return editorui::VectorField("##Value", *static_cast<glm::vec<Size, T, glm::defaultp>*>(value), desc, mixed);
}

EditResult Enum(const core::TypeInfo& type, void* value, bool isMixed)
{
    std::int64_t current = 0;
    std::memcpy(&current, value, std::min(type.m_size, sizeof(current)));
    std::vector<const char*> names;
    names.reserve(type.m_enumValues.size());
    std::optional<std::size_t> selected;
    for (std::size_t i = 0; i < type.m_enumValues.size(); ++i)
    {
        names.push_back(type.m_enumValues[i].m_name.c_str());
        // Compared by the bytes of the type, so that the sign does not matter.
        if (std::memcmp(&type.m_enumValues[i].m_value, value, std::min(type.m_size, sizeof(current))) == 0)
        {
            selected = i;
        }
    }
    const EditResult result = editorui::ComboField("##Value", selected, names, isMixed);
    if (result.changed && selected && *selected < type.m_enumValues.size())
    {
        std::memcpy(value, &type.m_enumValues[*selected].m_value, std::min(type.m_size, sizeof(current)));
    }
    return result;
}

// A text that is only applied when the user leaves it, such as a path: a partial one means nothing.
EditResult CommittedText(std::string& text, const char* hint, bool isMixed)
{
    // Only one field is typed in at a time. Game Thread.
    static ImGuiID editedId = 0;
    static std::string edited;
    static bool isChanged = false;

    const ImGuiID id = ImGui::GetID("##Value");
    std::string buffer = editedId == id ? edited : text;
    const EditResult typed = editorui::TextField("##Value", buffer, hint, isMixed);
    if (typed.started)
    {
        editedId = id;
        isChanged = false;
    }
    EditResult result{.started = typed.started, .finished = typed.finished, .cancelled = typed.cancelled};
    if (editedId == id)
    {
        edited = buffer;
        isChanged = isChanged || typed.changed;
        if (typed.finished || typed.cancelled)
        {
            result.changed = typed.finished && isChanged;
            result.changedComponents = result.changed ? 0xFF : 0;
            text = buffer;
            editedId = 0;
        }
    }
    return result;
}

EditResult Asset(core::AssetId& asset, bool isMixed)
{
    char hint[48] = "None (logical path)";
    if (asset.m_value != 0)
    {
        std::snprintf(hint, sizeof(hint), "Asset 0x%016" PRIX64, static_cast<std::uint64_t>(asset.m_value));
    }
    std::string path;
    const EditResult result = CommittedText(path, hint, isMixed);
    if (result.changed)
    {
        asset = path.empty() ? core::AssetId{} : core::AssetId::FromPath(path);
    }
    return result;
}

EditResult TagValue(const InspectorContext& context, engine::Tag& tag, bool isMixed)
{
    std::string text;
    if (tag.m_value != 0)
    {
        char number[24];
        std::snprintf(number, sizeof(number), "0x%016" PRIX64, tag.m_value);
        text = context.tags != nullptr ? context.tags->GetText(tag) : std::string(number);
    }
    const EditResult result = CommittedText(text, "None", isMixed);
    if (result.changed)
    {
        if (text.empty())
        {
            tag = {};
        }
        else
        {
            tag = context.tags != nullptr ? context.tags->Add(text) : engine::Tag::FromName(text);
        }
    }
    return result;
}

EditResult Reference(const InspectorContext& context, engine::EntityReference& reference, bool isMixed)
{
    if (context.scene == nullptr)
    {
        editorui::MutedText("No scene");
        return {};
    }
    const engine::SceneContext scene = context.scene->GetContext();
    const engine::Entity current = scene.ids.Find(reference.m_id);
    const std::string preview = isMixed ? std::string("\xE2\x80\x94")
        : reference.m_id.m_value == 0   ? std::string("None")
        : current == engine::kNullEntity ? std::string("Missing")
                                         : EntityAppearance::GetName(scene.world, current);
    EditResult result;
    if (ImGui::BeginCombo("##Value", preview.c_str()))
    {
        if (ImGui::Selectable("None", reference.m_id.m_value == 0))
        {
            reference.m_id = {};
            result = Once();
        }
        for (const engine::Entity entity : scene.world.GetRegistry().view<engine::Entity>())
        {
            const engine::SceneEntityId id = scene.ids.Get(entity);
            if (id.m_value == 0)
            {
                continue;
            }
            ImGui::PushID(static_cast<int>(static_cast<std::uint64_t>(entity)));
            if (ImGui::Selectable(EntityAppearance::GetName(scene.world, entity).c_str(), id == reference.m_id))
            {
                reference.m_id = id;
                result = Once();
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    return result;
}

EditResult Layers(const InspectorContext& context, std::uint32_t& mask, bool isMixed)
{
    char preview[32] = "\xE2\x80\x94";
    if (!isMixed)
    {
        std::snprintf(preview, sizeof(preview), "%s",
                      mask == 0xFFFF'FFFFu ? "Everything" : mask == 0 ? "Nothing" : "Mixed layers");
    }
    EditResult result;
    if (ImGui::BeginCombo("##Value", preview))
    {
        for (std::uint8_t layer = 0; layer < engine::LayerMask::kLayerCount; ++layer)
        {
            const std::string_view name = context.layers != nullptr ? context.layers->GetName(layer) : "";
            char label[64];
            std::snprintf(label, sizeof(label), "%u %.*s", static_cast<unsigned>(layer), static_cast<int>(name.size()),
                          name.data());
            bool isSet = (mask & (1u << layer)) != 0;
            if (ImGui::Checkbox(label, &isSet))
            {
                mask ^= 1u << layer;
                result = Once();
            }
        }
        ImGui::EndCombo();
    }
    return result;
}

} // namespace

bool ValueField::IsLeafStruct(const core::TypeInfo& type) noexcept
{
    return type.m_name == "AssetId" || type.m_name == "Tag" || type.m_name == "EntityReference";
}

EditResult ValueField::Draw(const InspectorContext& context, const core::TypeInfo& type,
                            const core::Metadata& metadata, void* value, std::uint8_t mixedComponents)
{
    const bool isMixed = mixedComponents != 0;
    const bool isColor = MetadataReader::GetFlag(metadata, PropertyMetadata::kColor);
    // Such as an emissive color: its limit says that it goes beyond 1.
    const bool isHdr = MetadataReader::GetNumber(metadata, PropertyMetadata::kMax, 1.0) > 1.0;
    switch (type.m_kind)
    {
    case core::TypeKind::Bool: return editorui::CheckboxField("##Value", *static_cast<bool*>(value), isMixed);
    case core::TypeKind::Int8: return Number<std::int8_t>(metadata, value, isMixed);
    case core::TypeKind::Int16: return Number<std::int16_t>(metadata, value, isMixed);
    case core::TypeKind::Int32: return Number<std::int32_t>(metadata, value, isMixed);
    case core::TypeKind::Int64: return Number<std::int64_t>(metadata, value, isMixed);
    case core::TypeKind::UInt8: return Number<std::uint8_t>(metadata, value, isMixed);
    case core::TypeKind::UInt16: return Number<std::uint16_t>(metadata, value, isMixed);
    case core::TypeKind::UInt32:
        return MetadataReader::GetFlag(metadata, PropertyMetadata::kLayerMask)
            ? Layers(context, *static_cast<std::uint32_t*>(value), isMixed)
            : Number<std::uint32_t>(metadata, value, isMixed);
    case core::TypeKind::UInt64: return Number<std::uint64_t>(metadata, value, isMixed);
    case core::TypeKind::Float: return Number<float>(metadata, value, isMixed);
    case core::TypeKind::Double: return Number<double>(metadata, value, isMixed);
    case core::TypeKind::String:
    {
        std::string& text = *static_cast<std::string*>(value);
        return MetadataReader::GetFlag(metadata, PropertyMetadata::kMultiline)
            ? editorui::TextAreaField("##Value", text, 4, isMixed)
            : editorui::TextField("##Value", text, nullptr, isMixed);
    }
    case core::TypeKind::Enum: return Enum(type, value, isMixed);
    case core::TypeKind::Vector:
    {
        if (type.m_name == "Vec3" && isColor)
        {
            return editorui::ColorField("##Value", *static_cast<glm::vec3*>(value), isHdr, isMixed);
        }
        if (type.m_name == "Vec4" && isColor)
        {
            return editorui::ColorField("##Value", *static_cast<glm::vec4*>(value), isHdr, isMixed);
        }
        if (type.m_name == "Vec2")
        {
            return VectorOf<2, float>(metadata, value, mixedComponents);
        }
        if (type.m_name == "Vec3")
        {
            return VectorOf<3, float>(metadata, value, mixedComponents);
        }
        if (type.m_name == "Vec4")
        {
            return VectorOf<4, float>(metadata, value, mixedComponents);
        }
        if (type.m_name == "DVec3")
        {
            return VectorOf<3, double>(metadata, value, mixedComponents);
        }
        break;
    }
    case core::TypeKind::Struct:
        if (type.m_name == "AssetId")
        {
            if (context.assets != nullptr)
            {
                const char* const kind = MetadataReader::GetText(metadata, PropertyMetadata::kAssetType);
                return context.assets->Draw(*static_cast<core::AssetId*>(value),
                                            kind != nullptr ? AssetPresentation::FindType(kind)
                                                            : core::AssetType::Unknown,
                                            isMixed);
            }
            return Asset(*static_cast<core::AssetId*>(value), isMixed);
        }
        if (type.m_name == "Tag")
        {
            return TagValue(context, *static_cast<engine::Tag*>(value), isMixed);
        }
        if (type.m_name == "EntityReference")
        {
            return Reference(context, *static_cast<engine::EntityReference*>(value), isMixed);
        }
        break;
    case core::TypeKind::Array: break;
    }
    editorui::MutedText("Cannot be edited");
    return {};
}

} // namespace reality::editor
