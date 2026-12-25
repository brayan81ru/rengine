#pragma once

#include <RealityAssetMeta/MaterialGraph/MaterialGraphDiagnostic.h>
#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityEditor/MaterialGraph/GraphShaderJobDesc.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace reality::editor
{

// Compiles the shader of the graph that is being edited, without saving it, with "AssetCooker --compile-graph" as a process
// of its own: the editor links neither DXC nor the cooker, as with CookQueue.
//
// Only the last request matters: while one runs, a new one waits, and replaces the one that was waiting.
//
// Ownership: MaterialGraphEditor. Threads: the Game Thread; each run has a thread of its own. Destroying it during a run does
// not wait: the result is abandoned.
class GraphShaderJob
{
public:
    struct Result
    {
        std::uint64_t m_request = 0;
        // Empty: it failed, and there is at least one error in m_diagnostics.
        std::optional<core::GeneratedMaterialShader> m_shader{};
        std::vector<assetmeta::MaterialGraphDiagnostic> m_diagnostics{};
    };

    explicit GraphShaderJob(GraphShaderJobDesc desc);
    ~GraphShaderJob();

    GraphShaderJob(const GraphShaderJob&) = delete;
    GraphShaderJob& operator=(const GraphShaderJob&) = delete;

    // source: the text of the .rmatgraph. name: the asset path of the .rmat. Returns the number of the request.
    std::uint64_t Request(std::string source, std::string name);

    // Once per frame. The result of a run that ended, also if there is a newer request: compare m_request.
    std::optional<Result> Update();

    bool IsBusy() const noexcept { return m_running != nullptr || m_pending.has_value(); }

private:
    struct Input
    {
        std::uint64_t m_request = 0;
        std::string m_source{};
        std::string m_name{};
    };
    struct Running;

    GraphShaderJobDesc m_desc;
    std::optional<Input> m_pending;
    std::shared_ptr<Running> m_running; // Shared with its thread.
    std::thread m_thread;
    std::uint64_t m_lastRequest = 0;
};

} // namespace reality::editor
