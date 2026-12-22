#include <RealityRenderCore/RDG/RdgCompileOptions.h>

#include <RealityCore/CVar/CVar.h>

namespace reality::rendercore
{

namespace
{

core::CVar<bool> CVarCullPasses("r.RDG.CullPasses", true, "Skip the passes whose results nobody uses.");
core::CVar<bool> CVarMergePasses("r.RDG.MergePasses", true, "Put compatible raster passes in one render pass.");

} // namespace

RdgCompileOptions RdgCompileOptions::FromCVars()
{
    return {CVarCullPasses.Get(), CVarMergePasses.Get()};
}

} // namespace reality::rendercore
