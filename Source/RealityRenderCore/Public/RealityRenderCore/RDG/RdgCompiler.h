#pragma once

#include <memory>

namespace reality::rendercore
{

class RenderGraph;
struct RdgCompiledGraph;
struct RdgCompileOptions;

// Turns the declaration of a frame into an execution plan. It uses only the CPU, and neither the Device nor
// the CVars, so it is tested without a GPU. The same input always gives the same output.
//
// 1. Dependencies: for each subresource, or buffer, between every write and the uses around it.
// 2. Culling: a pass runs if it has NeverCull, or if it produces contents that are used by a pass that runs
//    or that are the final ones of an imported resource. Contents replaced with Clear or Discard before
//    anyone uses them do not count. Source: the reference counting of O'Donnell, GDC 2017.
// 3. Order: any one that respects the dependencies. Among the passes that are ready, first the one that can
//    be merged with the current group, and then the one declared first.
// 4. Groups: see RdgPassGroup.
// 5. Transitions and full barriers of each group.
// 6. Lifetimes, from which TransientResourcePool shares memory.
//
// Ownership: whoever renders. It keeps its working memory, to allocate nothing in the following frames.
// Threads: one at a time, any.
class RdgCompiler
{
public:
    RdgCompiler();
    ~RdgCompiler();

    RdgCompiler(const RdgCompiler&) = delete;
    RdgCompiler& operator=(const RdgCompiler&) = delete;

    // Replaces the contents of result. Mistakes in the declaration that can only be seen in the whole
    // graph, such as reading a transient resource that nobody wrote, are asserted; without asserts, those
    // contents are undefined but the plan is still valid.
    void Compile(const RenderGraph& graph, const RdgCompileOptions& options, RdgCompiledGraph& result);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rendercore
