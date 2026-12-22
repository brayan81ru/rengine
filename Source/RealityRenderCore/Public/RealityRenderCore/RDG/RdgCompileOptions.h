#pragma once

namespace reality::rendercore
{

// What RdgCompiler may do. Apart from the CVars so that tests do not depend on global state.
struct RdgCompileOptions
{
    bool cullPasses = true;
    bool mergePasses = true;

    // CVars, so changes apply to the next graph:
    // - r.RDG.CullPasses: skip the passes whose results nobody uses. Defaults to true.
    // - r.RDG.MergePasses: put compatible raster passes in one render pass. Defaults to true. Turn it off
    //   to measure the GPU time of each pass apart.
    static RdgCompileOptions FromCVars();
};

} // namespace reality::rendercore
