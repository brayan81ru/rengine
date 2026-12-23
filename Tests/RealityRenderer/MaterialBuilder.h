#pragma once

#include "../RealityCore/TestAssets.h"

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/MaterialAddressMode.h>
#include <RealityCore/Formats/MaterialFilter.h>
#include <RealityCore/Formats/MaterialParameterType.h>

#include <initializer_list>
#include <string_view>

// A .rmat of Core_PBR without anything, to which a test adds what it needs. The names, in the order of the file: sorted.
class MaterialBuilder
{
public:
    explicit MaterialBuilder(std::string_view shader = "Core_PBR");

    MaterialBuilder& Blend(reality::core::MaterialBlendMode mode);
    MaterialBuilder& TwoSided();
    MaterialBuilder& Parameter(std::string_view name, std::initializer_list<float> values);
    MaterialBuilder& Texture(std::string_view name, reality::core::AssetId texture,
                             reality::core::MaterialFilter filter = reality::core::MaterialFilter::Nearest,
                             std::uint8_t texCoordSet = 0);
    // Of the last texture, which repeats by default.
    MaterialBuilder& Address(reality::core::MaterialAddressMode u, reality::core::MaterialAddressMode v);

    MaterialBuilder& Option(std::string_view name, std::uint32_t value);
    MaterialBuilder& AlphaCutoff(float value);
    // Makes it an instance.
    MaterialBuilder& Parent(reality::core::AssetId master);

    std::vector<std::byte> Build() const { return m_material.Build(); }

private:
    reality::core::FileString Append(std::string_view text);

    TestMaterial m_material;
};
