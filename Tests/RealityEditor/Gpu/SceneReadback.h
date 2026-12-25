// The image of the scene that a FrameRenderer draws, read back by the tests.
#pragma once

#include <RealityEngine/Application/FrameProxy.h>
#include <RealityEngine/Application/IFrameCapture.h>
#include <RealityRHI/Resources/TextureReadback.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <vector>

namespace reality::editortests
{

// The image of the scene of the frame that asks for it.
class SceneReadback final : public engine::IFrameCapture
{
public:
    explicit SceneReadback(rhi::Device& device)
        : m_readback(device)
    {
    }

    void Poll() override {}

    engine::FrameCaptureSource SelectSource(const engine::FrameProxy& proxy) override
    {
        return proxy.m_tag != 0 ? engine::FrameCaptureSource::Scene : engine::FrameCaptureSource::None;
    }

    void AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId texture) override
    {
        rendercore::RdgPassBuilder pass = graph.AddPass("Parity", rendercore::RdgPassKind::Copy);
        pass.Flags(rendercore::RdgPassFlags::NeverCull);
        pass.Read(texture, rendercore::RdgAccess::CopyRead);
        pass.Execute([this, texture](const rendercore::RdgPassContext& context) {
            m_isRecorded = m_readback.Record(context.GetCommandList(), context.GetTexture(texture));
        });
    }

    void MarkSubmitted() override
    {
        if (m_isRecorded)
        {
            m_readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
            m_isRecorded = false;
        }
    }

    std::vector<std::byte> Read()
    {
        std::vector<std::byte> texels(static_cast<std::size_t>(m_readback.GetLayout().GetByteSize()));
        REQUIRE(m_readback.Read(texels));
        return texels;
    }

private:
    rhi::TextureReadback m_readback;
    bool m_isRecorded = false;
};

} // namespace reality::editortests
