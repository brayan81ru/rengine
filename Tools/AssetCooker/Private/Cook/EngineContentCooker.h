#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookRequest.h>
#include <Cook/CookSettings.h>
#include <Output/CookedAsset.h>

#include <vector>

namespace reality::core
{
class MaterialShaderRegistry;
class ThreadPool;
}

namespace reality::cooker
{

class CookCache;

// The content that the engine gives every project (CookRequest::engineContentDirectory), cooked next to it with the same
// settings of the target: images, .rmaterial, which name textures of the engine, and models without materials. Its materials
// may not be instances.
//
// Stateless. Threads: that of the run.
class EngineContentCooker
{
public:
    EngineContentCooker() = delete;

    // Appends to assets those of the engine that the project does not already give. With
    // CookRequest::engineContentOnDemand, only those that one of assets depends on, directly or through others of the engine.
    // The meshes that need the default material then depend on it, if it is there.
    static void Cook(const CookRequest& request, const CookSettings& settings,
                     const core::MaterialShaderRegistry& shaders, const CookCache& cache,
                     core::ThreadPool& pool, std::vector<CookedAsset>& assets, CookReport& report);
};

} // namespace reality::cooker
