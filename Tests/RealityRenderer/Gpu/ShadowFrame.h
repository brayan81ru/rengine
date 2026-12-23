#pragma once

#include "ShadowFixture.h"

#include "Culling/CullingSettings.h"
#include "GpuScene/SceneBufferIds.h"
#include "Meshlets/MeshletSettings.h"

struct ShadowFixture::Frame
{
    reality::renderer::CullingSettings culling;
    reality::renderer::MeshletSettings meshlets;
    reality::renderer::SceneBufferIds ids;
    bool isUsingClusters = false;
};
