// TextureResources without a GPU, for the tests of what reads them. It replaces, when the test is
// linked, every function of the one of the library, which the GPU tests use.
#include "Resources/TextureResources.h"

#include <RealityCore/Assets/TextureView.h>

#include <nvrhi/nvrhi.h>

#include <optional>

namespace
{

// Only its dimension matters.
class FakeTexture final : public nvrhi::RefCounter<nvrhi::ITexture>
{
public:
    explicit FakeTexture(nvrhi::TextureDimension dimension) { m_desc.dimension = dimension; }

    const nvrhi::TextureDesc& getDesc() const override { return m_desc; }
    nvrhi::Object getNativeView(nvrhi::ObjectType, nvrhi::Format, nvrhi::TextureSubresourceSet,
                                nvrhi::TextureDimension, bool, std::optional<nvrhi::ComponentMapping>) override
    {
        return nullptr;
    }

private:
    nvrhi::TextureDesc m_desc;
};

} // namespace

namespace reality::renderer
{

TextureResources::TextureResources(const RendererContext& context) noexcept
    : m_context(context)
{
}

TextureResources::~TextureResources() = default;

bool TextureResources::Load(core::AssetId id, const core::TextureView& view, rhi::ResourceUploader&)
{
    static_cast<void>(m_context);
    GpuTexture texture;
    texture.texture = nvrhi::TextureHandle::Create(new FakeTexture(
        view.Is3D() ? nvrhi::TextureDimension::Texture3D : nvrhi::TextureDimension::Texture2D));
    texture.serial = m_nextSerial++;
    texture.index = rhi::BindlessTextureIndex{static_cast<std::uint32_t>(100 + texture.serial)}; // From 101.
    return m_textures.emplace(id.m_value, texture).second;
}

void TextureResources::Release(core::AssetId id)
{
    m_textures.erase(id.m_value);
}

void TextureResources::Retire(core::AssetId id)
{
    m_textures.erase(id.m_value);
}

void TextureResources::FreeRetired()
{
}

const GpuTexture* TextureResources::Find(core::AssetId id) const noexcept
{
    const auto found = m_textures.find(id.m_value);
    return found != m_textures.end() ? &found->second : nullptr;
}

} // namespace reality::renderer
