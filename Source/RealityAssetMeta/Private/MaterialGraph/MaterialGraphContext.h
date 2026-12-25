#pragma once

namespace reality::assetmeta
{

struct MaterialGraphSource;

// What the emitters of the material nodes read of the generation: the user data of the GraphCodeSession.
struct MaterialGraphContext
{
    const MaterialGraphSource* m_source = nullptr;
};

} // namespace reality::assetmeta
