#include <RealityEngine/Game/GameScene.h>

#include "Scene/SceneLog.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/SceneFileView.h>
#include <RealityCore/Log/Log.h>
#include <RealityEngine/Camera/SceneCamera.h>
#include <RealityEngine/Game/SceneAssets.h>
#include <RealityEngine/Scene/GameLoop.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneData.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Serialization/SceneLoader.h>
#include <RealityEngine/Serialization/SceneSerializer.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <optional>
#include <utility>

namespace reality::engine
{

struct GameScene::Impl
{
    struct Scene
    {
        Scene()
            : ids(loop.GetWorld())
        {
        }

        GameLoop loop;
        SceneEntityIds ids;
    };

    Impl(SceneAssets& sceneAssets, core::InputSystem& inputSystem)
        : assets(sceneAssets)
        , input(inputSystem)
    {
    }

    void Fail(std::string reason)
    {
        error = "Cannot open " + pendingName + ": " + std::move(reason);
        handle = {};
        pending.reset();
        status = GameSceneStatus::Failed;
        REALITY_LOG(LogScene, Error, "{}", error);
    }

    // The next scene, as far as the loads allow.
    void Advance()
    {
        if (!handle.IsNull())
        {
            if (handle.GetStatus() == core::AssetLoadStatus::Pending)
            {
                return;
            }
            const core::SceneView* const view = handle.Get();
            if (view == nullptr)
            {
                Fail("it cannot be loaded");
                return;
            }
            SceneData data;
            if (!SceneSerializer(assets.GetTypes())
                     .Read(view->GetArchive(), core::AssetType::Scene, data)
                     .IsSuccess())
            {
                Fail("it is not a valid scene");
                return;
            }
            handle = {};
            assets.GetPrefabs().RequestAll(data);
            pending = std::move(data);
        }
        if (!pending)
        {
            return;
        }
        for (const PrefabInstanceData& instance : pending->m_instances)
        {
            if (assets.GetPrefabs().GetStatus(instance.m_prefab) == core::AssetLoadStatus::Pending)
            {
                return;
            }
        }
        auto next = std::make_unique<Scene>();
        const SceneContext context{next->loop.GetWorld(), next->ids, assets.GetComponents(), assets.GetTypes(),
                                   assets.GetPrefabs()};
        if (!SceneLoader(context).Load(*pending).IsSuccess())
        {
            Fail("its content cannot be created");
            return;
        }
        next->loop.GetWorld().GetTransforms().Update();
        next->loop.Start();
        scene = std::move(next);
        pending.reset();
        error.clear();
        status = GameSceneStatus::Running;
        REALITY_LOG(LogScene, Info, "Scene {} is running", pendingName);
    }

    SceneAssets& assets;
    core::InputSystem& input; // For the systems of the game: there are none yet.
    std::unique_ptr<Scene> scene;
    core::AssetHandle<core::SceneView> handle; // While the file loads.
    std::optional<SceneData> pending; // While the prefabs load.
    std::string pendingName;
    std::string error;
    GameSceneStatus status = GameSceneStatus::Empty;
    bool isPaused = false;
    std::optional<std::chrono::steady_clock::time_point> previous; // Of the last Update.
    std::chrono::steady_clock::time_point gameTime{}; // What the loop receives: without the pauses.
};

GameScene::GameScene(SceneAssets& assets, core::InputSystem& input)
    : m_impl(std::make_unique<Impl>(assets, input))
{
}

GameScene::~GameScene() = default;

void GameScene::Open(std::string_view scenePath)
{
    REALITY_ASSERT(!scenePath.empty());
    m_impl->pending.reset();
    m_impl->error.clear();
    m_impl->pendingName = std::string(scenePath);
    m_impl->status = GameSceneStatus::Loading;
    m_impl->handle = m_impl->assets.GetLoader().Load<core::SceneView>(core::AssetId::FromPath(scenePath));
}

void GameScene::Open(SceneData scene, std::string name)
{
    m_impl->handle = {};
    m_impl->error.clear();
    m_impl->pendingName = std::move(name);
    m_impl->status = GameSceneStatus::Loading;
    m_impl->assets.GetPrefabs().RequestAll(scene);
    m_impl->pending = std::move(scene);
}

GameSceneStatus GameScene::GetStatus() const noexcept
{
    return m_impl->status;
}

const std::string& GameScene::GetError() const noexcept
{
    return m_impl->error;
}

void GameScene::SetPaused(bool isPaused)
{
    m_impl->isPaused = isPaused;
}

bool GameScene::IsPaused() const noexcept
{
    return m_impl->isPaused;
}

void GameScene::Step(float seconds)
{
    if (!m_impl->scene || !m_impl->isPaused)
    {
        return;
    }
    m_impl->gameTime += std::chrono::duration_cast<std::chrono::steady_clock::duration>(
        std::chrono::duration<float>(seconds));
    static_cast<void>(m_impl->scene->loop.Tick(m_impl->gameTime));
}

void GameScene::Update(std::chrono::steady_clock::time_point now)
{
    Impl& impl = *m_impl;
    impl.Advance();
    const auto elapsed = impl.previous ? now - *impl.previous : std::chrono::steady_clock::duration::zero();
    impl.previous = now;
    if (impl.scene && !impl.isPaused)
    {
        impl.gameTime += elapsed;
        static_cast<void>(impl.scene->loop.Tick(impl.gameTime));
    }
}

void GameScene::Extract(rhi::Extent2D extent, renderer::SceneProxy& proxy)
{
    if (!m_impl->scene)
    {
        proxy.Clear();
        return;
    }
    const World& world = m_impl->scene->loop.GetWorld();
    m_impl->assets.GetExtractor().Extract(world, SceneCamera::Find(world, m_impl->scene->ids), extent, proxy);
}

World* GameScene::GetWorld() noexcept
{
    return m_impl->scene ? &m_impl->scene->loop.GetWorld() : nullptr;
}

} // namespace reality::engine
