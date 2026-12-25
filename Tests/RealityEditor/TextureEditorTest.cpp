#include "MaterialProject.h"

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/CookPolicy.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Assets/AssetMetaDocument.h>
#include <RealityEditor/Commands/PropertyOverrideCommand.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditor/Texture/TextureFacts.h>

#include <doctest/doctest.h>

using namespace reality;
using namespace reality::editor;

namespace
{

TextureFacts ReadCooked(const MaterialProject& project)
{
    const auto bytes = core::FileSystem::ReadBinary(project.cooked / "Textures" / "Checker.dds");
    REQUIRE(bytes);
    core::TextureView texture;
    REQUIRE(core::TextureView::Open(*bytes, texture) == core::AssetReadResult::Success);
    return TextureFacts::Read(texture);
}

} // namespace

TEST_CASE("TextureEditor: the settings have metadata and undo, and change the facts of the cooked texture")
{
    MaterialProject project;
    core::TypeRegistry types;
    assetmeta::AssetMetaTypes::Register(types);
    types.Freeze();

    const TextureFacts before = ReadCooked(project);
    CHECK(before.m_isSrgb);
    CHECK_FALSE(before.m_isHdr);
    CHECK(before.m_width > 16);
    CHECK(before.m_mipCount > 1);
    CHECK(before.m_byteSize > 0);

    const std::string paths[] = {"Textures/Checker.png"};
    std::vector<std::string> errors;
    const auto document = AssetMetaDocument::Open(types, project.sources, paths, assetmeta::CookPolicy{}, errors);
    REQUIRE(document);
    AssetMetaPropertySource& source = document->GetSource();
    for (const core::PropertyInfo& property : source.Describe({"Cook", {}}).m_type->m_properties)
    {
        INFO(property.m_name);
        CHECK(property.m_metadata.contains(core::PropertyMetadata::kDisplayName));
        CHECK(property.m_metadata.contains(core::PropertyMetadata::kTooltip));
    }

    const std::vector<PropertyObject> objects{document->GetAssets().front().m_object};
    const PropertyHandle size(source, objects, {"Cook", "MaxDimension"});
    document->GetHistory().Push("Override", std::make_unique<PropertyOverrideCommand>(
                                                source, source, size.GetAddress(), objects, true));
    PropertyValue value = source.Read(objects.front(), size.GetAddress());
    REQUIRE(value.Get<std::uint32_t>() != nullptr);
    *value.Get<std::uint32_t>() = 16;
    CHECK(document->GetSession().SetOnce(size, value) == PropertyWriteResult::Success);
    CHECK(document->GetHistory().Undo());
    CHECK(document->GetHistory().Undo());
    CHECK_FALSE(document->IsModified());
    CHECK(document->GetHistory().Redo());
    CHECK(document->GetHistory().Redo());

    CHECK(document->Apply(errors).size() == 1);
    project.Cook();
    const TextureFacts after = ReadCooked(project);
    CHECK(after.m_width == 16);
    CHECK(after.m_mipCount < before.m_mipCount);
    CHECK(after.m_byteSize < before.m_byteSize);
}
