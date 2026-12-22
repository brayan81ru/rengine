#pragma once

#include <nvrhi/nvrhi.h>

#include <optional>

// A texture without a GPU, to import into graphs that are only compiled.
class FakeTexture final : public nvrhi::ITexture
{
public:
    explicit FakeTexture(nvrhi::ResourceStates initialState = nvrhi::ResourceStates::ShaderResource)
    {
        m_desc.width = 64;
        m_desc.height = 64;
        m_desc.format = nvrhi::Format::RGBA8_UNORM;
        m_desc.initialState = initialState;
        m_desc.keepInitialState = initialState != nvrhi::ResourceStates::Unknown;
    }

    const nvrhi::TextureDesc& getDesc() const override { return m_desc; }
    nvrhi::Object getNativeView(nvrhi::ObjectType, nvrhi::Format, nvrhi::TextureSubresourceSet,
                                nvrhi::TextureDimension, bool, std::optional<nvrhi::ComponentMapping>) override
    {
        return nullptr;
    }
    unsigned long AddRef() override { return 1; }
    unsigned long Release() override { return 1; }
    unsigned long GetRefCount() override { return 1; }

private:
    nvrhi::TextureDesc m_desc;
};
