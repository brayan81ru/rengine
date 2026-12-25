#include "VillageExport.h"

#include "../SandboxLog.h"
#include "../SandboxSceneFile.h"
#include "../SceneSettings.h"
#include "VillageBuilder.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEngine/Scene/World.h>

namespace reality::sandbox
{

bool VillageExport::Write(const std::filesystem::path& assetDirectory, const std::filesystem::path& file)
{
    core::AssetLoadError error = core::AssetLoadError::None;
    const auto source = core::LooseAssetSource::Open(assetDirectory, error);
    if (!source)
    {
        REALITY_LOG(LogSandbox, Error, "The village needs the cooked assets");
        return false;
    }
    core::ThreadPool workers(1);
    core::AssetLoader loader(*source, workers);
    engine::World world;
    SandboxSceneFile scene(world, loader);
    SceneSettings::Apply(world, VillageBuilder::Build(world));
    return scene.Save(file);
}

} // namespace reality::sandbox
