#include <RealityCore/Material/MaterialLayout.h>
#include <RealityCore/Material/MaterialShaderDesc.h>

#include <doctest/doctest.h>

using namespace reality::core;

TEST_CASE("MaterialLayout: without parameters, a block is only its header")
{
    const MaterialLayout layout{MaterialShaderDesc{}};
    CHECK(layout.GetSize() == MaterialLayout::kHeaderSize);
}

TEST_CASE("MaterialLayout: values follow each other without padding, in the order of the description")
{
    MaterialShaderDesc desc;
    desc.m_parameters = {{"A", MaterialParameterType::Float, {}},
                         {"B", MaterialParameterType::Float3, {}},
                         {"C", MaterialParameterType::Float2, {}},
                         {"D", MaterialParameterType::Float4, {}}};
    desc.m_textures.resize(2);
    const MaterialLayout layout(desc);
    CHECK(layout.GetParameterOffset(0) == 16);
    CHECK(layout.GetParameterOffset(1) == 20);
    CHECK(layout.GetParameterOffset(2) == 32);
    CHECK(layout.GetParameterOffset(3) == 40);
    CHECK(layout.GetTextureOffset(0) == 56);
    CHECK(layout.GetTextureOffset(1) == 60);
    CHECK(layout.GetSize() == 64); // Exactly full.

    desc.m_textures.resize(3);
    CHECK(MaterialLayout(desc).GetSize() == 80);
}
