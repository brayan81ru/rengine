#include <RealityEngine/ImGui/ImGuiSession.h>

#include "ImGui/ImGuiInputFilter.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Input/IClipboard.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Log/LogCategoryMacros.h>
#include <RealityEngine/ImGui/ImGuiFrameDesc.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace reality::engine
{
namespace
{

static_assert(sizeof(ImDrawVert) == sizeof(renderer::ImGuiVertex));
static_assert(offsetof(ImDrawVert, pos) == offsetof(renderer::ImGuiVertex, x));
static_assert(offsetof(ImDrawVert, uv) == offsetof(renderer::ImGuiVertex, u));
static_assert(offsetof(ImDrawVert, col) == offsetof(renderer::ImGuiVertex, color));

REALITY_DEFINE_LOG_CATEGORY(LogImGui, "ImGui", Info);

core::CVar<bool> CVarEnabled("sys.ImGui.Enabled", REALITY_SHIPPING == 0, "Whether Dear ImGui is created.",
                             core::CVarFlags::StartupOnly | core::CVarFlags::DevelopmentOnly);
core::CVar<float> CVarScale("sys.ImGui.Scale", 1.0f, "Scale of the text and sizes of Dear ImGui, [0.5, 4].");

constexpr float kMinScale = 0.5f;
constexpr float kMaxScale = 4.0f;
constexpr float kMinDeltaTime = 1.0e-5f; // Dear ImGui rejects zero.

bool s_hasSession = false;

} // namespace

struct ImGuiSession::Impl
{
    Impl(core::IInputSource& source, core::IClipboard& clipboardToUse)
        : clipboard(clipboardToUse)
        , filter(source)
    {
    }

    void UpdateTexture(ImTextureData& texture, renderer::ImGuiProxy& proxy);
    void CopyDrawData(const ImDrawData& data, renderer::ImGuiProxy& proxy);

    core::IClipboard& clipboard;
    ImGuiInputFilter filter;
    ImGuiContext* context = nullptr;
    ImGuiStyle baseStyle; // Without scale.
    std::string clipboardText;
    std::string clipboardInput; // With the terminator that the interface does not ask for.
    float scale = 1.0f;
    std::uint32_t nextTexture = 1;
    bool isCallbackLogged = false;
    bool isForeignTextureLogged = false;
    bool wantsKeyboard = false;
    bool wantsMouse = false;
};

void ImGuiSession::Impl::UpdateTexture(ImTextureData& texture, renderer::ImGuiProxy& proxy)
{
    const bool isCreate = texture.Status == ImTextureStatus_WantCreate;
    if (isCreate || texture.Status == ImTextureStatus_WantUpdates)
    {
        REALITY_ASSERT(texture.Format == ImTextureFormat_RGBA32);
        if (isCreate)
        {
            texture.SetTexID(static_cast<ImTextureID>(nextTexture++));
        }
        renderer::ImGuiTextureUpdate& update = proxy.textures.emplace_back();
        update.id = static_cast<renderer::ImGuiTextureId>(texture.GetTexID());
        update.width = static_cast<std::uint32_t>(texture.Width);
        update.height = static_cast<std::uint32_t>(texture.Height);
        update.pixels.resize(static_cast<std::size_t>(texture.GetSizeInBytes()));
        std::memcpy(update.pixels.data(), texture.GetPixels(), update.pixels.size());
        texture.SetStatus(ImTextureStatus_OK);
    }
    else if (texture.Status == ImTextureStatus_WantDestroy && texture.UnusedFrames > 0)
    {
        if (texture.GetTexID() != ImTextureID_Invalid)
        {
            proxy.textures.emplace_back().id = static_cast<renderer::ImGuiTextureId>(texture.GetTexID());
        }
        texture.SetTexID(ImTextureID_Invalid);
        texture.SetStatus(ImTextureStatus_Destroyed);
    }
}

void ImGuiSession::Impl::CopyDrawData(const ImDrawData& data, renderer::ImGuiProxy& proxy)
{
    for (const ImDrawList* list : data.CmdLists)
    {
        const auto baseVertex = static_cast<std::uint32_t>(proxy.vertices.size());
        const auto vertexCount = static_cast<std::size_t>(list->VtxBuffer.Size);
        proxy.vertices.resize(baseVertex + vertexCount);
        if (vertexCount != 0)
        {
            // As bytes: GCC warns about a memcpy into a type with default member initializers.
            std::memcpy(static_cast<void*>(proxy.vertices.data() + baseVertex), list->VtxBuffer.Data,
                        vertexCount * sizeof(ImDrawVert));
        }
        for (const ImDrawCmd& command : list->CmdBuffer)
        {
            if (command.UserCallback != nullptr)
            {
                if (command.UserCallback != ImDrawCallback_ResetRenderState && !isCallbackLogged)
                {
                    isCallbackLogged = true;
                    REALITY_LOG(LogImGui, Warning, "Draw callbacks are not supported and are left out");
                }
                continue;
            }
            if (command.ElemCount == 0)
            {
                continue;
            }
            // Only the textures of Dear ImGui have data: the rest are values of whoever called Image.
            if (command.TexRef._TexData == nullptr)
            {
                if (!isForeignTextureLogged)
                {
                    isForeignTextureLogged = true;
                    REALITY_LOG(LogImGui, Warning,
                                "Images with a texture that is not of Dear ImGui are not supported and are left out");
                }
                continue;
            }
            const auto firstIndex = static_cast<std::uint32_t>(proxy.indices.size());
            proxy.indices.resize(firstIndex + static_cast<std::size_t>(command.ElemCount));
            const ImDrawIdx* const indices = list->IdxBuffer.Data + command.IdxOffset;
            const std::uint32_t vertexOffset = baseVertex + command.VtxOffset;
            for (std::uint32_t i = 0; i < command.ElemCount; ++i)
            {
                proxy.indices[firstIndex + i] = vertexOffset + indices[i];
            }
            proxy.draws.push_back({
                .clip = glm::vec4(command.ClipRect.x, command.ClipRect.y, command.ClipRect.z, command.ClipRect.w),
                .texture = static_cast<renderer::ImGuiTextureId>(command.GetTexID()),
                .firstIndex = firstIndex,
                .indexCount = command.ElemCount,
            });
        }
    }
}

std::unique_ptr<ImGuiSession> ImGuiSession::Create(core::IInputSource& source, core::IClipboard& clipboard)
{
    if (!CVarEnabled.Get())
    {
        return nullptr;
    }
    REALITY_ASSERT_MSG(!s_hasSession, "Only one ImGuiSession at a time");
    s_hasSession = true;

    auto impl = std::make_unique<Impl>(source, clipboard);
    IMGUI_CHECKVERSION();
    impl->context = ImGui::CreateContext();
    ImGui::SetCurrentContext(impl->context);

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.BackendPlatformName = "reality_engine";
    io.BackendRendererName = "reality_renderer";
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
    platform.Platform_ClipboardUserData = impl.get();
    platform.Platform_GetClipboardTextFn = [](ImGuiContext*) -> const char* {
        Impl& self = *static_cast<Impl*>(ImGui::GetPlatformIO().Platform_ClipboardUserData);
        self.clipboardText = self.clipboard.GetText();
        return self.clipboardText.c_str();
    };
    platform.Platform_SetClipboardTextFn = [](ImGuiContext*, const char* text) {
        Impl& self = *static_cast<Impl*>(ImGui::GetPlatformIO().Platform_ClipboardUserData);
        self.clipboardInput = text != nullptr ? text : "";
        self.clipboard.SetText(self.clipboardInput);
    };

    ImGui::StyleColorsDark();
    impl->baseStyle = ImGui::GetStyle();
    return std::unique_ptr<ImGuiSession>(new ImGuiSession(std::move(impl)));
}

ImGuiSession::ImGuiSession(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

ImGuiSession::~ImGuiSession()
{
    ImGui::SetCurrentContext(m_impl->context);
    // The GPU textures belong to the ImGuiRenderer, which releases them on its own.
    for (ImTextureData* texture : ImGui::GetPlatformIO().Textures)
    {
        if (texture->RefCount == 1)
        {
            texture->SetTexID(ImTextureID_Invalid);
            texture->SetStatus(ImTextureStatus_Destroyed);
        }
    }
    ImGui::DestroyContext(m_impl->context);
    s_hasSession = false;
}

core::IInputSource& ImGuiSession::GetInputSource() noexcept
{
    return m_impl->filter;
}

void ImGuiSession::BeginFrame(const ImGuiFrameDesc& desc)
{
    ImGui::SetCurrentContext(m_impl->context);
    ImGuiIO& io = ImGui::GetIO();
    const bool isEmpty = desc.windowSize.IsEmpty();
    io.DisplaySize = ImVec2(static_cast<float>(desc.windowSize.width), static_cast<float>(desc.windowSize.height));
    io.DisplayFramebufferScale =
        isEmpty || desc.framebufferSize.IsEmpty()
            ? ImVec2(1.0f, 1.0f)
            : ImVec2(static_cast<float>(desc.framebufferSize.width) / io.DisplaySize.x,
                     static_cast<float>(desc.framebufferSize.height) / io.DisplaySize.y);
    io.DeltaTime = desc.seconds > 0.0f && std::isfinite(desc.seconds) ? desc.seconds : kMinDeltaTime;

    const float requested = CVarScale.Get();
    const float scale = std::isfinite(requested) ? std::clamp(requested, kMinScale, kMaxScale) : 1.0f;
    if (scale != m_impl->scale)
    {
        m_impl->scale = scale;
        ImGuiStyle& style = ImGui::GetStyle();
        style = m_impl->baseStyle;
        style.ScaleAllSizes(scale);
        style.FontScaleMain = scale;
    }

    ImGui::NewFrame();

    // Dear ImGui keeps the focus after a click outside with a button other than the left one.
    if (!io.WantCaptureMouse)
    {
        for (int button = 0; button < ImGuiMouseButton_COUNT; ++button)
        {
            if (ImGui::IsMouseClicked(button))
            {
                ImGui::SetWindowFocus(nullptr);
                break;
            }
        }
    }
    // The filter reads them from here.
    // The window that Dear ImGui keeps for what is drawn outside of any window takes the focus without being seen.
    const ImGuiWindow* const focused = m_impl->context->NavWindow;
    io.WantCaptureKeyboard = io.WantCaptureKeyboard
        || (focused != nullptr && focused->WasActive && !focused->RootWindow->IsFallbackWindow);
    m_impl->wantsKeyboard = io.WantCaptureKeyboard;
    m_impl->wantsMouse = io.WantCaptureMouse;
}

void ImGuiSession::EndFrame(renderer::ImGuiProxy& proxy)
{
    ImGui::SetCurrentContext(m_impl->context);
    ImGui::Render();
    const ImDrawData& data = *ImGui::GetDrawData();

    proxy.Clear();
    // Before the draws, which ask for the ids of the textures.
    if (data.Textures != nullptr)
    {
        for (ImTextureData* texture : *data.Textures)
        {
            m_impl->UpdateTexture(*texture, proxy);
        }
    }
    if (data.DisplaySize.x <= 0.0f || data.DisplaySize.y <= 0.0f)
    {
        return;
    }
    proxy.displayPosition = glm::vec2(data.DisplayPos.x, data.DisplayPos.y);
    proxy.displaySize = glm::vec2(data.DisplaySize.x, data.DisplaySize.y);
    m_impl->CopyDrawData(data, proxy);
}

bool ImGuiSession::WantsKeyboard() const noexcept
{
    return m_impl->wantsKeyboard;
}

bool ImGuiSession::WantsMouse() const noexcept
{
    return m_impl->wantsMouse;
}

} // namespace reality::engine
