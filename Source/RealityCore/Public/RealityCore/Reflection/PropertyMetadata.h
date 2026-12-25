#pragma once

#include <array>
#include <string_view>

namespace reality::core
{

// The keys of Metadata that the editor understands. Any other one is a mistake, see MetadataValidator. They are neither
// saved in scenes nor a validation: the engine checks its values on its own.
//
//   .Property<&Light::m_range>("Range", {{"DisplayName", "Range"}, {"Tooltip", "..."}, {"Min", 0.0}, {"Unit", "m"}})
//
// Numbers are double, also for integers; texts, std::string in UTF-8; flags, bool, and absent is false.
class PropertyMetadata
{
public:
    PropertyMetadata() = delete;

    // Presentation. The first two are mandatory in every property that is not Hidden, and in every component type.
    static constexpr std::string_view kDisplayName = "DisplayName";
    static constexpr std::string_view kTooltip = "Tooltip";
    static constexpr std::string_view kCategory = "Category"; // Of the type: group of the menu that adds components.
    static constexpr std::string_view kOrder = "Order"; // Number. Without it, 0; ties keep the order of registration.
    static constexpr std::string_view kHidden = "Hidden";
    static constexpr std::string_view kReadOnly = "ReadOnly";

    // Numbers, and the scalars of a Vector. The names of editorui::NumericFieldDesc.
    static constexpr std::string_view kMin = "Min";
    static constexpr std::string_view kMax = "Max";
    static constexpr std::string_view kSoftMin = "SoftMin"; // Both or none.
    static constexpr std::string_view kSoftMax = "SoftMax";
    static constexpr std::string_view kStep = "Step";
    static constexpr std::string_view kUnit = "Unit"; // Text. "m", "lx", "\xC2\xB0"...
    static constexpr std::string_view kLogarithmic = "Logarithmic"; // Only with the soft range.
    static constexpr std::string_view kRadians = "Radians"; // Stored in radians and shown in degrees, limits included.

    // Meaning.
    static constexpr std::string_view kColor = "Color"; // A Vec3 or Vec4 in linear Rec. 709.
    static constexpr std::string_view kAssetType = "AssetType"; // Text, of an AssetId or an array of them: "Mesh"...
    static constexpr std::string_view kLayerMask = "LayerMask"; // A UInt32.
    static constexpr std::string_view kMultiline = "Multiline"; // A String.

    // Conditions, see PropertyCondition.
    static constexpr std::string_view kVisibleIf = "VisibleIf";
    static constexpr std::string_view kEnabledIf = "EnabledIf";

    static constexpr std::array kAll{
        kDisplayName, kTooltip,     kCategory, kOrder, kHidden,    kReadOnly,  kMin,       kMax,       kSoftMin,   kSoftMax,
        kStep,        kUnit,        kLogarithmic, kRadians, kColor, kAssetType, kLayerMask, kMultiline, kVisibleIf, kEnabledIf,
    };
};

} // namespace reality::core
