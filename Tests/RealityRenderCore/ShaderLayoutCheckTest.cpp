#include "Shaders/ShaderLayoutCheck.h"

#include "FakeBindingLayout.h"

#include <RealityRenderCore/Shaders/ShaderReflection.h>

#include <doctest/doctest.h>

using namespace reality::rendercore;

namespace
{

using Item = nvrhi::BindingLayoutItem;

nvrhi::BindingLayoutDesc Desc(std::initializer_list<Item> items,
                              nvrhi::ShaderType visibility = nvrhi::ShaderType::Compute)
{
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = visibility;
    for (const Item& item : items)
    {
        desc.addItem(item);
    }
    return desc;
}

nvrhi::BindingLayoutVector Layouts(const nvrhi::BindingLayoutDesc& desc)
{
    nvrhi::BindingLayoutVector layouts;
    layouts.push_back(nvrhi::BindingLayoutHandle::Create(new FakeBindingLayout(desc)));
    return layouts;
}

// A structured buffer at t0, a constant buffer at b0 and a texture array of 2 at t1, with push constants.
ShaderReflection Shader()
{
    ShaderReflection shader;
    shader.stage = nvrhi::ShaderType::Compute;
    shader.bindings = {{0, 0, 1, ShaderBindingType::Buffer, "g_Data"},
                       {0, 1, 2, ShaderBindingType::Texture, "g_Textures"},
                       {0, 256, 1, ShaderBindingType::ConstantBuffer, "g_Constants"}};
    shader.pushConstantBytes = 8;
    return shader;
}

Item Textures(std::uint32_t count)
{
    return Item::Texture_SRV(1).setSize(count);
}

std::string Check(const nvrhi::BindingLayoutDesc& desc)
{
    return ShaderLayoutCheck::Check(Shader(), Layouts(desc));
}

} // namespace

TEST_CASE("Layouts that have what the shader uses, and more, are valid")
{
    CHECK(Check(Desc({Item::StructuredBuffer_SRV(0), Textures(2), Item::VolatileConstantBuffer(0),
                      Item::PushConstants(0, 16), Item::Sampler(5)}))
              .empty());
    CHECK(ShaderLayoutCheck::Check(ShaderReflection{}, {}).empty());
}

TEST_CASE("Each thing that a layout lacks is one line with the name, set and binding")
{
    const std::string nothing = ShaderLayoutCheck::Check(Shader(), {});
    CHECK(nothing.find("\"g_Data\" (set 0, binding 0)") != std::string::npos);
    CHECK(nothing.find("\"g_Textures\" (set 0, binding 1)") != std::string::npos);
    CHECK(nothing.find("\"g_Constants\" (set 0, binding 256)") != std::string::npos);
    CHECK(nothing.find("push constants") != std::string::npos);

    // Wrong type, too few elements, missing slot and too few bytes.
    const std::string wrong = Check(Desc({Item::StructuredBuffer_UAV(0), Textures(1), Item::ConstantBuffer(1),
                                          Item::PushConstants(0, 4)}));
    CHECK(wrong.find("g_Data") != std::string::npos);
    CHECK(wrong.find("g_Textures") != std::string::npos);
    CHECK(wrong.find("g_Constants") != std::string::npos);
    CHECK(wrong.find("push constants") != std::string::npos);

    const nvrhi::BindingLayoutDesc complete = Desc({Item::StructuredBuffer_SRV(0), Textures(2),
                                                    Item::ConstantBuffer(0), Item::PushConstants(0, 8)});
    nvrhi::BindingLayoutDesc hidden = complete;
    hidden.visibility = nvrhi::ShaderType::Pixel;
    CHECK_FALSE(Check(hidden).empty());

    nvrhi::BindingLayoutDesc spaces = complete;
    spaces.registerSpaceIsDescriptorSet = true;
    CHECK(Check(spaces).find("registerSpaceIsDescriptorSet") != std::string::npos);
}

TEST_CASE("A bindless table is checked by the position of its register spaces")
{
    ShaderReflection shader;
    shader.stage = nvrhi::ShaderType::Compute;
    // Two arrays may share the place, as in Bindless.hlsli.
    shader.bindings = {{0, 0, ShaderBinding::kUnbounded, ShaderBindingType::Texture, "g_2D"},
                       {0, 0, ShaderBinding::kUnbounded, ShaderBindingType::Texture, "g_Cube"}};
    nvrhi::BindlessLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::All;
    desc.maxCapacity = 16;
    desc.addRegisterSpace(Item::Texture_SRV(0));
    nvrhi::BindingLayoutVector layouts;
    layouts.push_back(nvrhi::BindingLayoutHandle::Create(new FakeBindingLayout(desc)));
    CHECK(ShaderLayoutCheck::Check(shader, layouts).empty());

    shader.bindings[1].binding = 1;
    CHECK(ShaderLayoutCheck::Check(shader, layouts).find("g_Cube") != std::string::npos);
    shader.bindings[1] = {0, 0, 1, ShaderBindingType::Buffer, "g_Buffer"};
    CHECK(ShaderLayoutCheck::Check(shader, layouts).find("g_Buffer") != std::string::npos);

    // An unbounded array does not fit in a regular layout.
    shader.bindings.resize(1);
    CHECK_FALSE(ShaderLayoutCheck::Check(shader, Layouts(Desc({Item::Texture_SRV(0)}))).empty());
}

TEST_CASE("AllGraphics does not reach the task and mesh stages")
{
    const nvrhi::BindingLayoutDesc desc =
        Desc({Item::StructuredBuffer_SRV(0)}, nvrhi::ShaderType::AllGraphics);
    ShaderReflection shader;
    shader.bindings = {{0, 0, 1, ShaderBindingType::Buffer, "g_Data"}};
    for (const nvrhi::ShaderType stage : {nvrhi::ShaderType::Amplification, nvrhi::ShaderType::Mesh})
    {
        shader.stage = stage;
        CHECK_FALSE(ShaderLayoutCheck::Check(shader, Layouts(desc)).empty());
    }
    shader.stage = nvrhi::ShaderType::Vertex;
    CHECK(ShaderLayoutCheck::Check(shader, Layouts(desc)).empty());
}
