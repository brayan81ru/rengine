#pragma once

#include "RendererContext.h"

#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/ResourceUploader.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>

#include <cstddef>

// A context for what only keeps it: its objects do not exist, so using one is undefined behavior. For the parts of the
// renderer that work without a device.
class FakeRendererContext
{
public:
    explicit FakeRendererContext(bool isRayTracing = false) noexcept { m_context.isRayTracing = isRayTracing; }

    const reality::renderer::RendererContext& Get() const noexcept { return m_context; }

    // One without anything to submit never uses its device.
    reality::rhi::ResourceUploader& GetUploader() noexcept { return m_uploader; }

private:
    template <class T>
    struct Storage
    {
        alignas(T) std::byte bytes[sizeof(T)]{};

        T& Get() noexcept { return *reinterpret_cast<T*>(bytes); }
    };

    Storage<reality::rhi::Device> m_device;
    Storage<reality::rendercore::PipelineLibrary> m_pipelines;
    Storage<reality::rhi::BindlessTables> m_tables;
    Storage<reality::rhi::SamplerCache> m_samplers;
    Storage<reality::rendercore::BindingSetCache> m_bindingSets;
    reality::rhi::ResourceUploader m_uploader{m_device.Get()};
    reality::renderer::RendererContext m_context{m_device.Get(), m_pipelines.Get(), m_tables.Get(), m_samplers.Get(),
                                                 m_bindingSets.Get()};
};
