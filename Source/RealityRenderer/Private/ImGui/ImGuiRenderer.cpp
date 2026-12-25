#include <RealityRenderer/ImGui/ImGuiRenderer.h>

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/DynamicBuffer.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/ImGuiConstants.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Resources/ResourceUploader.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRHI/Resources/TextureSubresourceData.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderer/ImGui/ImGuiImage.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>
#include <ShaderLayouts/ImGui/ImGui.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::ImGui::ImGui::ImGuiVertex::Matches<ImGuiVertex>());
static_assert(shaderlayout::ImGui::ImGui::ImGuiConstants::Matches<ImGuiConstants>());

constexpr std::uint32_t kVerticesSlot = 0;
constexpr std::uint32_t kIndicesSlot = 1;
constexpr std::uint32_t kSamplerSlot = 2;
constexpr std::uint32_t kPushConstantsSlot = 3;

constexpr std::uint32_t kInitialVertices = 4096;
constexpr std::uint32_t kInitialIndices = 8192;

constexpr std::uint32_t kBytesPerTexel = 4;

constexpr std::uint32_t kNoImage = 0xFFFFFFFFu;

// So that values that are not ids, which could be different in every frame, do not fill the memory nor the log.
constexpr std::size_t kMaxReportedImages = 64;

struct Texture
{
    nvrhi::TextureHandle texture;
    rhi::BindlessTextureIndex index = rhi::BindlessTextureIndex::Invalid;
};

// An ImGuiImage in this frame.
struct Image
{
    ImGuiImage source;
    std::uint32_t textureFlags = 0;
    bool isUsed = false; // Something that will be seen has it.
    // Only while the pass is recorded: a texture of the graph is not known before.
    rhi::BindlessTextureIndex index = rhi::BindlessTextureIndex::Invalid;
};

// An ImGuiDraw that will be seen.
struct VisibleDraw
{
    nvrhi::Rect scissor;
    ImGuiConstants constants;
    std::uint32_t vertexCount = 0;
    std::uint32_t image = kNoImage; // Of Impl::images: it gives constants.texture.
};

// The first pixel whose center is not before edge, limited to the output.
int ToPixel(float edge, std::uint32_t extent) noexcept
{
    return static_cast<int>(std::ceil(std::clamp(edge, 0.0f, static_cast<float>(extent)) - 0.5f));
}

bool IsRdg(const ImGuiImage& image) noexcept
{
    return image.texture != rendercore::RdgTextureId::Invalid;
}

} // namespace

struct ImGuiRenderer::Impl
{
    Impl(rhi::Device& device, rendercore::PipelineLibrary& pipelines, rhi::BindlessTables& tables,
         rhi::SamplerCache& samplers, nvrhi::Format format)
        : bindingSets(device)
        , context{device, pipelines, tables, samplers, bindingSets}
        , uploader(device)
        , outputFormat(format)
    {
    }

    ~Impl()
    {
        for (const auto& [id, texture] : textures)
        {
            context.tables.Release(texture.index);
        }
    }

    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;

    bool Initialize();

    // false, with the reason logged, if it could not be created or written.
    bool Write(const ImGuiTextureUpdate& update);
    void Release(ImGuiTextureId id);

    void SetImages(std::span<const ImGuiImage> sources);
    // The place in images of what id shows, marked as used and with its flags. kNoImage if there is nothing to draw.
    std::uint32_t UseImage(ImGuiTextureId id, const rendercore::RenderGraph& graph, rendercore::RdgTextureId output);
    // nullptr if it can be shown.
    const char* FindProblem(const ImGuiImage& image, const rendercore::RenderGraph& graph,
                            rendercore::RdgTextureId output) const;
    void ReportImage(ImGuiTextureId id, const char* problem);

    void CollectDraws(const ImGuiProxy& proxy, const rendercore::RenderGraph& graph, rendercore::RdgTextureId output);
    void Draw(const rendercore::RdgPassContext& passContext, nvrhi::IBindingSet& set);

    rendercore::BindingSetCache bindingSets;
    RendererContext context; // The buffers refer to it.
    rhi::ResourceUploader uploader;
    nvrhi::Format outputFormat;

    std::unique_ptr<DynamicBuffer> vertices;
    std::unique_ptr<DynamicBuffer> indices;
    nvrhi::SamplerHandle sampler;
    nvrhi::BindingLayoutHandle layout;
    rendercore::GraphicsPipelineId pipeline{};

    std::unordered_map<ImGuiTextureId, Texture> textures;
    std::vector<Image> images; // Of the last AddPass, by id.
    std::vector<VisibleDraw> draws; // The same.
    std::vector<ImGuiTextureId> reportedImages; // Already logged.
};

bool ImGuiRenderer::Impl::Initialize()
{
    vertices = DynamicBuffer::Create(context, "ImGuiVertices", sizeof(ImGuiVertex), kInitialVertices);
    indices = DynamicBuffer::Create(context, "ImGuiIndices", sizeof(std::uint32_t), kInitialIndices);

    nvrhi::SamplerDesc samplerDesc;
    samplerDesc.setAllFilters(true);
    samplerDesc.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    sampler = context.samplers.Get(samplerDesc);

    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::AllGraphics;
    desc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kVerticesSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kIndicesSlot))
        .addItem(nvrhi::BindingLayoutItem::Sampler(kSamplerSlot))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(ImGuiConstants)));
    layout = GpuFactory::CreateLayout(context.device, desc);
    if (!vertices || !indices || !sampler || !layout)
    {
        return false;
    }

    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"ImGui/ImGui", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{"ImGui/ImGui", "mainPS", nvrhi::ShaderType::Pixel, {}};
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.rasterState.scissorEnable = true;
    request.renderState.depthStencilState.depthTestEnable = false;
    request.renderState.depthStencilState.depthWriteEnable = false;
    request.renderState.blendState.targets[0]
        .setBlendEnable(true)
        .setSrcBlend(nvrhi::BlendFactor::One)
        .setDestBlend(nvrhi::BlendFactor::InvSrcAlpha)
        .setSrcBlendAlpha(nvrhi::BlendFactor::One)
        .setDestBlendAlpha(nvrhi::BlendFactor::InvSrcAlpha);
    context.tables.AddLayouts(request.bindingLayouts);
    request.bindingLayouts.push_back(layout);
    request.framebufferInfo.addColorFormat(outputFormat);
    pipeline = context.pipelines.Request(request, rendercore::PipelineUrgency::Required);
    if (context.pipelines.GetStatus(pipeline) == rendercore::PipelineStatus::Failed)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of Dear ImGui could not be created");
        return false;
    }
    return true;
}

bool ImGuiRenderer::Impl::Write(const ImGuiTextureUpdate& update)
{
    const auto id = static_cast<std::uint32_t>(update.id);
    const std::uint32_t maxSize = context.device.GetCaps().maxTextureSize2D;
    if (update.id == ImGuiTextureId::Invalid || IsExternal(update.id) || std::max(update.width, update.height) > maxSize
        || update.pixels.size() != std::uint64_t{update.width} * update.height * kBytesPerTexel)
    {
        REALITY_LOG(LogRenderer, Error,
                    "Texture {} of Dear ImGui: {} x {} texels with {} bytes are not valid, or more than the {} texels "
                    "of the device",
                    id, update.width, update.height, update.pixels.size(), maxSize);
        return false;
    }

    rhi::TextureSubresourceData data;
    data.texels = update.pixels;

    const auto found = textures.find(update.id);
    if (found != textures.end())
    {
        const nvrhi::TextureDesc& desc = found->second.texture->getDesc();
        if (desc.width == update.width && desc.height == update.height)
        {
            // In the queue of the GPU, so the frames in flight still see what it had.
            return uploader.UploadTexture(*found->second.texture, data);
        }
        REALITY_ASSERT_MSG(false, "A texture of Dear ImGui cannot change its size");
        return false;
    }

    nvrhi::TextureDesc desc;
    desc.width = update.width;
    desc.height = update.height;
    desc.format = nvrhi::Format::SRGBA8_UNORM;
    desc.debugName = std::format("ImGuiTexture {}", id);
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    Texture texture;
    texture.texture = GpuFactory::CreateTexture(context.device, desc);
    if (!texture.texture || !uploader.UploadTexture(*texture.texture, data))
    {
        return false;
    }
    texture.index = context.tables.Add(*texture.texture);
    if (texture.index == rhi::BindlessTextureIndex::Invalid)
    {
        return false;
    }
    textures.emplace(update.id, std::move(texture));
    return true;
}

void ImGuiRenderer::Impl::Release(ImGuiTextureId id)
{
    const auto found = textures.find(id);
    if (found != textures.end())
    {
        context.tables.Release(found->second.index);
        textures.erase(found);
    }
}

void ImGuiRenderer::Impl::SetImages(std::span<const ImGuiImage> sources)
{
    images.clear();
    for (const ImGuiImage& source : sources)
    {
        REALITY_ASSERT(IsExternal(source.id));
        REALITY_ASSERT(!IsRdg(source) || source.asset == nullptr);
        images.push_back({.source = source});
    }
    std::ranges::sort(images, {}, [](const Image& image) { return image.source.id; });
    REALITY_ASSERT_MSG(std::ranges::adjacent_find(images, {}, [](const Image& image) { return image.source.id; })
                           == images.end(),
                       "An image of Dear ImGui is given twice");
}

void ImGuiRenderer::Impl::ReportImage(ImGuiTextureId id, const char* problem)
{
    if (reportedImages.size() < kMaxReportedImages && std::ranges::find(reportedImages, id) == reportedImages.end())
    {
        reportedImages.push_back(id);
        REALITY_LOG(LogRenderer, Warning, "Image {:#x} of Dear ImGui is not drawn: {}", static_cast<std::uint32_t>(id),
                    problem);
    }
}

const char* ImGuiRenderer::Impl::FindProblem(const ImGuiImage& image, const rendercore::RenderGraph& graph,
                                             rendercore::RdgTextureId output) const
{
    nvrhi::Format format = nvrhi::Format::UNKNOWN;
    bool isPlain2D = false;
    if (IsRdg(image))
    {
        if (image.texture == output)
        {
            return "it is the output of the pass";
        }
        const rendercore::RdgTextureDesc& desc = graph.GetResources()[ToIndex(image.texture)].texture;
        format = desc.format;
        isPlain2D = desc.dimension == nvrhi::TextureDimension::Texture2D;
    }
    else
    {
        const nvrhi::TextureDesc& desc = image.asset->getDesc();
        format = desc.format;
        isPlain2D = desc.dimension == nvrhi::TextureDimension::Texture2D;
    }
    if (!isPlain2D)
    {
        return "it is not a plain 2D texture";
    }
    const nvrhi::FormatKind kind = nvrhi::getFormatInfo(format).kind;
    if (kind == nvrhi::FormatKind::Integer || kind == nvrhi::FormatKind::DepthStencil
        || (context.device.GetNvrhi().queryFormatSupport(format) & nvrhi::FormatSupport::ShaderSample)
            == nvrhi::FormatSupport::None)
    {
        return "its format is not a color that the device can filter";
    }
    return nullptr;
}

std::uint32_t ImGuiRenderer::Impl::UseImage(ImGuiTextureId id, const rendercore::RenderGraph& graph,
                                            rendercore::RdgTextureId output)
{
    const auto found =
        std::ranges::lower_bound(images, id, {}, [](const Image& image) { return image.source.id; });
    if (found == images.end() || found->source.id != id)
    {
        ReportImage(id, "its id is not registered");
        return kNoImage;
    }
    Image& image = *found;
    if (!IsRdg(image.source) && image.source.asset == nullptr)
    {
        return kNoImage;
    }
    if (!image.isUsed)
    {
        if (const char* const problem = FindProblem(image.source, graph, output))
        {
            ReportImage(id, problem);
            return kNoImage;
        }
        const nvrhi::Format format = IsRdg(image.source)
            ? graph.GetResources()[ToIndex(image.source.texture)].texture.format
            : image.source.asset->getDesc().format;
        const nvrhi::FormatInfo& info = nvrhi::getFormatInfo(format);
        const bool isLinear = info.isSRGB || info.kind == nvrhi::FormatKind::Float;
        image.textureFlags =
            (isLinear ? 0u : kImGuiTextureEncoded) | (image.source.isOpaque ? kImGuiTextureOpaque : 0u);
        image.isUsed = true;
    }
    return static_cast<std::uint32_t>(found - images.begin());
}

void ImGuiRenderer::Impl::CollectDraws(const ImGuiProxy& proxy, const rendercore::RenderGraph& graph,
                                       rendercore::RdgTextureId output)
{
    const rendercore::RdgTextureDesc& target = graph.GetResources()[ToIndex(output)].texture;
    const std::uint32_t width = target.width;
    const std::uint32_t height = target.height;
    draws.clear();
    if (proxy.displaySize.x <= 0.0f || proxy.displaySize.y <= 0.0f)
    {
        return;
    }
    const glm::vec2 extent(static_cast<float>(width), static_cast<float>(height));
    const glm::vec2 pixelsPerUnit = extent / proxy.displaySize;
    ImGuiConstants constants;
    // NVRHI flips the viewport of Vulkan: +Y is up in clip space.
    constants.scale = glm::vec2(2.0f, -2.0f) / proxy.displaySize;
    constants.translation = glm::vec2(-1.0f, 1.0f) - proxy.displayPosition * constants.scale;
    constants.isOutputSrgb = nvrhi::getFormatInfo(outputFormat).isSRGB ? 1u : 0u;

    for (const ImGuiDraw& draw : proxy.draws)
    {
        REALITY_ASSERT(draw.indexCount % 3 == 0
                       && std::uint64_t{draw.firstIndex} + draw.indexCount <= proxy.indices.size());
        const glm::vec2 clipMin = (glm::vec2(draw.clip.x, draw.clip.y) - proxy.displayPosition) * pixelsPerUnit;
        const glm::vec2 clipMax = (glm::vec2(draw.clip.z, draw.clip.w) - proxy.displayPosition) * pixelsPerUnit;
        const nvrhi::Rect scissor(ToPixel(clipMin.x, width), ToPixel(clipMax.x, width), ToPixel(clipMin.y, height),
                                  ToPixel(clipMax.y, height));
        if (draw.indexCount == 0 || scissor.minX >= scissor.maxX || scissor.minY >= scissor.maxY)
        {
            continue;
        }
        std::uint32_t image = kNoImage;
        if (IsExternal(draw.texture))
        {
            image = UseImage(draw.texture, graph, output);
            if (image == kNoImage)
            {
                continue;
            }
            constants.texture = 0;
            constants.textureFlags = images[image].textureFlags;
        }
        else
        {
            const auto texture = textures.find(draw.texture);
            if (texture == textures.end())
            {
                continue;
            }
            constants.texture = static_cast<std::uint32_t>(texture->second.index);
            constants.textureFlags = 0;
        }
        constants.firstIndex = draw.firstIndex;
        draws.push_back({scissor, constants, draw.indexCount, image});
    }
}

void ImGuiRenderer::Impl::Draw(const rendercore::RdgPassContext& passContext, nvrhi::IBindingSet& set)
{
    nvrhi::IFramebuffer& framebuffer = passContext.GetFramebuffer();
    nvrhi::ICommandList& commands = passContext.GetCommandList();
    nvrhi::GraphicsState state;
    state.pipeline = context.pipelines.Get(pipeline);
    if (state.pipeline == nullptr)
    {
        return;
    }
    // A view for this frame only. Everything that is submitted before its end may use it after Release.
    for (Image& image : images)
    {
        if (image.isUsed)
        {
            image.index = context.tables.Add(
                IsRdg(image.source) ? passContext.GetTexture(image.source.texture) : *image.source.asset);
        }
    }
    state.framebuffer = &framebuffer;
    state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
    context.tables.AddSets(state.bindings);
    state.bindings.push_back(&set);
    for (const VisibleDraw& draw : draws)
    {
        ImGuiConstants constants = draw.constants;
        if (draw.image != kNoImage)
        {
            constants.texture = static_cast<std::uint32_t>(images[draw.image].index);
            if (images[draw.image].index == rhi::BindlessTextureIndex::Invalid)
            {
                continue; // The table is full, which it has logged.
            }
        }
        state.viewport.scissorRects[0] = draw.scissor;
        commands.setGraphicsState(state);
        commands.setPushConstants(&constants, sizeof(constants));
        commands.draw(nvrhi::DrawArguments().setVertexCount(draw.vertexCount));
    }
    for (Image& image : images)
    {
        context.tables.Release(image.index);
        image.index = rhi::BindlessTextureIndex::Invalid;
    }
}

ImGuiRenderer::ImGuiRenderer(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

ImGuiRenderer::~ImGuiRenderer() = default;

std::unique_ptr<ImGuiRenderer> ImGuiRenderer::Create(rhi::Device& device, rendercore::PipelineLibrary& pipelines,
                                                     rhi::BindlessTables& tables, rhi::SamplerCache& samplers,
                                                     nvrhi::Format outputFormat)
{
    auto impl = std::make_unique<Impl>(device, pipelines, tables, samplers, outputFormat);
    if (!impl->Initialize())
    {
        return nullptr;
    }
    return std::unique_ptr<ImGuiRenderer>(new ImGuiRenderer(std::move(impl)));
}

bool ImGuiRenderer::ApplyTextures(const ImGuiProxy& proxy)
{
    Impl& impl = *m_impl;
    for (const ImGuiTextureUpdate& update : proxy.textures)
    {
        // Also if it could not be written: its contents would not be those that the draws expect.
        if (update.pixels.empty() || !impl.Write(update))
        {
            impl.Release(update.id);
        }
    }
    if (impl.uploader.Submit())
    {
        return true;
    }
    for (const ImGuiTextureUpdate& update : proxy.textures)
    {
        impl.Release(update.id); // Undefined contents.
    }
    return false;
}

void ImGuiRenderer::AddPass(rendercore::RenderGraph& graph, const ImGuiProxy& proxy, rendercore::RdgTextureId output,
                            std::span<const ImGuiImage> images)
{
    Impl& impl = *m_impl;
    impl.bindingSets.BeginFrame();
    impl.SetImages(images);
    impl.CollectDraws(proxy, graph, output);
    if (impl.draws.empty())
    {
        return;
    }

    const rendercore::RdgBufferId vertices =
        impl.vertices->AddUploadPass(graph, std::as_bytes(std::span(proxy.vertices)));
    const rendercore::RdgBufferId indices =
        impl.indices->AddUploadPass(graph, std::as_bytes(std::span(proxy.indices)));
    if (vertices == rendercore::RdgBufferId::Invalid || indices == rendercore::RdgBufferId::Invalid)
    {
        return;
    }
    nvrhi::BindingSetDesc desc;
    desc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kVerticesSlot, impl.vertices->Get()))
        .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kIndicesSlot, impl.indices->Get()))
        .addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, impl.sampler))
        .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(ImGuiConstants)));
    nvrhi::IBindingSet* const set = impl.bindingSets.Get(desc, *impl.layout); // Valid until the next AddPass.
    if (set == nullptr)
    {
        return;
    }

    rendercore::RdgPassBuilder pass = graph.AddPass("ImGui", rendercore::RdgPassKind::Raster);
    pass.Read(vertices, rendercore::RdgAccess::NonPixelShaderRead);
    pass.Read(indices, rendercore::RdgAccess::NonPixelShaderRead);
    for (auto image = impl.images.begin(); image != impl.images.end(); ++image)
    {
        // Several ids may show the same texture.
        const bool isDeclared = std::any_of(impl.images.begin(), image, [&](const Image& other) {
            return other.isUsed && other.source.texture == image->source.texture;
        });
        if (image->isUsed && IsRdg(image->source) && !isDeclared)
        {
            pass.Read(image->source.texture, rendercore::RdgAccess::PixelShaderRead);
        }
    }
    pass.Color({.texture = output, .load = rendercore::RdgLoad::Keep});
    pass.Execute([&impl, set](const rendercore::RdgPassContext& context) { impl.Draw(context, *set); });
}

} // namespace reality::renderer
