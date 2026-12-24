#include <RealityRenderCore/RDG/RdgAccessRules.h>

#include <doctest/doctest.h>

using namespace reality::rendercore;
using States = nvrhi::ResourceStates;

TEST_CASE("Depth textures are read by shaders also in DepthRead")
{
    CHECK(RdgAccessRules::ToStates(RdgAccess::ShaderRead, nvrhi::Format::RGBA8_UNORM) == States::ShaderResource);
    CHECK(RdgAccessRules::ToStates(RdgAccess::ShaderRead, nvrhi::Format::D32) ==
          (States::ShaderResource | States::DepthRead));
    CHECK(RdgAccessRules::ToStates(RdgAccess::DepthRead, nvrhi::Format::D32) == States::DepthRead);
    CHECK(RdgAccessRules::ToStates(RdgAccess::ConstantRead, nvrhi::Format::UNKNOWN) == States::ConstantBuffer);
}

TEST_CASE("Acceleration structures are read and built in their states")
{
    CHECK(RdgAccessRules::ToStates(RdgAccess::AccelStructRead, nvrhi::Format::UNKNOWN) == States::AccelStructRead);
    CHECK(RdgAccessRules::ToStates(RdgAccess::AccelStructWrite, nvrhi::Format::UNKNOWN) == States::AccelStructWrite);
    CHECK_FALSE(IsWrite(RdgAccess::AccelStructRead));
    CHECK(IsWrite(RdgAccess::AccelStructWrite));
    CHECK_FALSE(RdgAccessRules::CanCombine(States::AccelStructWrite, States::AccelStructRead, false));
}

TEST_CASE("Reads combine if their layouts allow it, writes never")
{
    CHECK(RdgAccessRules::CanCombine(States::PixelShaderResource, States::NonPixelShaderResource, true));
    CHECK(RdgAccessRules::CanCombine(States::ShaderResource, States::DepthRead, true));
    CHECK(RdgAccessRules::CanCombine(States::CopySource, States::ResolveSource, true));
    CHECK_FALSE(RdgAccessRules::CanCombine(States::ShaderResource, States::CopySource, true));
    CHECK_FALSE(RdgAccessRules::CanCombine(States::DepthRead, States::CopySource, true));
    CHECK(RdgAccessRules::CanCombine(States::ShaderResource, States::CopySource, false));
    CHECK(RdgAccessRules::CanCombine(States::VertexBuffer, States::IndexBuffer, false));
    CHECK_FALSE(RdgAccessRules::CanCombine(States::UnorderedAccess, States::UnorderedAccess, false));
    CHECK_FALSE(RdgAccessRules::CanCombine(States::CopyDest, States::CopySource, false));
}
