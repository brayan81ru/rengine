#include "PlayerApplication.h"

#include "PlayerLog.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Input/InputSystem.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Project/GameContent.h>
#include <RealityEngine/Application/ApplicationFrame.h>
#include <RealityEngine/Application/ApplicationHost.h>
#include <RealityEngine/Application/FrameProxy.h>
#include <RealityEngine/Application/GraphicsHost.h>
#include <RealityEngine/Game/GameScene.h>
#include <RealityEngine/Game/SceneAssets.h>
#include <RealityEngine/Project/ProjectSettings.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <string>

namespace reality::player
{

PlayerApplication::PlayerApplication(engine::ApplicationHost& host, core::CVarRegistry& cvars) noexcept
    : m_host(host)
    , m_cvars(cvars)
{
}

PlayerApplication::~PlayerApplication() = default;

std::unique_ptr<PlayerApplication> PlayerApplication::Create(engine::ApplicationHost& host, core::CVarRegistry& cvars,
                                                             const core::GameContent& content)
{
    const std::string startup = engine::ProjectSettings::GetStartupScene();
    if (startup.empty())
    {
        REALITY_LOG(LogPlayer, Error, "The game has no startup scene: sys.Project.StartupScene is empty");
        return nullptr;
    }
    std::unique_ptr<PlayerApplication> application(new PlayerApplication(host, cvars));
    application->m_input = std::make_unique<core::InputSystem>(host.GetGraphics().GetWindowSystem().GetInputSource());
    application->m_assets = engine::SceneAssets::Create(content.m_cookedDirectory, host.GetWorkers());
    if (!application->m_assets)
    {
        REALITY_LOG(LogPlayer, Error, "The game has no cooked assets");
        return nullptr;
    }
    application->m_scene = std::make_unique<engine::GameScene>(*application->m_assets, *application->m_input);
    application->m_scene->Open(startup);
    return application;
}

engine::LoadProgress PlayerApplication::GetLoadProgress() const
{
    // The assets of the scene are known once it is running and has been extracted.
    if (m_scene->GetStatus() == engine::GameSceneStatus::Loading)
    {
        return {.m_total = 0, .m_pending = 1};
    }
    return m_assets->GetExtractor().GetLoadProgress();
}

bool PlayerApplication::Update(const engine::ApplicationFrame& frame, engine::FrameProxy& proxy)
{
    if (frame.m_isCloseRequested)
    {
        return false;
    }
    m_input->Update();
    m_cvars.DispatchChanges();
    m_assets->Update();
    m_scene->Update(frame.m_now);
    if (m_scene->GetStatus() == engine::GameSceneStatus::Failed && m_scene->GetWorld() == nullptr)
    {
        m_hasFailed = true;
        return false;
    }
    proxy.m_sceneExtent = proxy.m_framebufferSize;
    proxy.m_sceneImage = renderer::ImGuiTextureId::Invalid;
    proxy.m_tag = 0;
    proxy.m_imgui.Clear();
    m_scene->Extract(proxy.m_sceneExtent, proxy.m_scene);
    return true;
}

} // namespace reality::player
