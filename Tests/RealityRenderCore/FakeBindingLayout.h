#pragma once

#include <nvrhi/nvrhi.h>

#include <utility>

// A binding layout without a device, for the tests of ShaderLayoutCheck.
class FakeBindingLayout final : public nvrhi::RefCounter<nvrhi::IBindingLayout>
{
public:
    explicit FakeBindingLayout(nvrhi::BindingLayoutDesc desc)
        : m_desc(std::move(desc))
    {
    }

    explicit FakeBindingLayout(const nvrhi::BindlessLayoutDesc& desc)
        : m_bindless(desc)
        , m_isBindless(true)
    {
    }

    const nvrhi::BindingLayoutDesc* getDesc() const override { return m_isBindless ? nullptr : &m_desc; }
    const nvrhi::BindlessLayoutDesc* getBindlessDesc() const override
    {
        return m_isBindless ? &m_bindless : nullptr;
    }

private:
    nvrhi::BindingLayoutDesc m_desc;
    nvrhi::BindlessLayoutDesc m_bindless;
    bool m_isBindless = false;
};
