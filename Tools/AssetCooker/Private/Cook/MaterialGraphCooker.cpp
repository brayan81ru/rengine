#include <Cook/MaterialGraphCooker.h>

#include <Cook/MaterialSourceTextures.h>
#include <Material/GeneratedShaderCompiler.h>

#include <RealityAssetMeta/Material/MaterialResolver.h>
#include <RealityAssetMeta/MaterialGraph/CompiledMaterialGraph.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphCompiler.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphFile.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Threading/ThreadPool.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

namespace reality::cooker
{

namespace
{

struct Graph
{
    std::string path{}; // Of its .rmat.
    std::optional<assetmeta::MaterialGraphSource> source{};
    std::optional<assetmeta::CompiledMaterialGraph> compiled{};
    std::optional<core::GeneratedMaterialShader> program{};
    std::vector<assetmeta::MaterialGraphDiagnostic> diagnostics{};
    std::string failure{};
};

std::optional<assetmeta::MaterialGraphSource> ReadGraph(const std::filesystem::path& sourceRoot,
                                                        const std::string& relativePath, const CookSettings& settings,
                                                        const assetmeta::MaterialNodeLibrary& library,
                                                        CookReport& report)
{
    const auto relative = core::Paths::FromUtf8(relativePath);
    const std::filesystem::path file = relative ? sourceRoot / *relative : std::filesystem::path();
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(file, error);
    if (error || size > settings.maxSourceBytes)
    {
        report.AddError(error ? "cannot read the file" : "the file is larger than sys.Cooker.MaxSourceFileMB");
        return std::nullopt;
    }
    const auto text = core::FileSystem::ReadText(file);
    if (!text)
    {
        report.AddError("cannot read the file");
        return std::nullopt;
    }
    std::vector<std::string> errors;
    auto source = assetmeta::MaterialGraphFile::Read(*text, library, errors);
    for (const std::string& message : errors)
    {
        report.AddError(message);
    }
    return source;
}

// "node 7 (Math.Divide.Float): message".
std::string Describe(const assetmeta::MaterialGraphSource& source,
                     const assetmeta::MaterialGraphDiagnostic& diagnostic)
{
    const core::GraphNode* const node = source.m_content.m_graph.FindNode(diagnostic.m_node);
    if (node == nullptr)
    {
        return diagnostic.m_message;
    }
    return "node " + std::to_string(diagnostic.m_node.m_value) + " (" + node->m_type->m_name +
           "): " + diagnostic.m_message;
}

} // namespace

void MaterialGraphCooker::Cook(const std::filesystem::path& sourceRoot, const std::vector<std::string>& relativePaths,
                               const CookSettings& settings, const core::MaterialShaderRegistry& shaders,
                               const GeneratedShaderCompiler& compiler, TextureLibrary& textures,
                               std::vector<PendingMaterial>& materials, const SourceCatalog& catalog,
                               CookReport& report)
{
    if (relativePaths.empty())
    {
        return;
    }
    const assetmeta::MaterialNodeLibrary library(shaders); // Before the graphs, which use its schema.
    std::vector<Graph> graphs(relativePaths.size());
    for (std::size_t i = 0; i < graphs.size(); ++i)
    {
        Graph& graph = graphs[i];
        report.SetContext(relativePaths[i]);
        graph.path = catalog.GetIdentity(relativePaths[i]) + ".rmat";
        graph.source = ReadGraph(sourceRoot, relativePaths[i], settings, library, report);
        if (graph.source)
        {
            graph.compiled = assetmeta::MaterialGraphCompiler::Compile(*graph.source, graph.path, library, shaders,
                                                                       graph.diagnostics);
        }
    }

    // DXC is the slow part. A task must not throw.
    {
        core::ThreadPool pool(settings.texture.workerCount != 0 ? settings.texture.workerCount
                                                                : core::ThreadPool::GetDefaultWorkerCount());
        std::vector<core::TaskHandle> tasks;
        for (Graph& graph : graphs)
        {
            if (graph.compiled)
            {
                tasks.push_back(pool.Submit([&graph, &compiler, &shaders] {
                    try
                    {
                        graph.program = compiler.Compile(*graph.compiled, shaders, graph.diagnostics);
                    }
                    catch (const std::exception& exception)
                    {
                        graph.failure = std::string("unexpected failure: ") + exception.what();
                    }
                }));
            }
        }
        for (const core::TaskHandle task : tasks)
        {
            pool.Wait(task);
        }
    }

    MaterialSourceTextures bound(textures);
    for (std::size_t i = 0; i < graphs.size(); ++i)
    {
        const Graph& graph = graphs[i];
        report.SetContext(relativePaths[i]);
        for (const assetmeta::MaterialGraphDiagnostic& diagnostic : graph.diagnostics)
        {
            const std::string message = Describe(*graph.source, diagnostic);
            diagnostic.m_severity == assetmeta::MaterialGraphDiagnostic::Severity::Error ? report.AddError(message)
                                                                                         : report.AddWarning(message);
        }
        if (!graph.failure.empty())
        {
            report.AddError(graph.failure);
        }
        if (!graph.program)
        {
            continue;
        }
        if (std::any_of(materials.begin(), materials.end(),
                        [&graph](const PendingMaterial& other) { return other.path == graph.path; }))
        {
            report.AddError("two materials would be written to \"" + graph.path + "\"");
            continue;
        }
        const assetmeta::MaterialSource source =
            assetmeta::MaterialGraphCompiler::MakeMaterial(*graph.source, graph.path);
        std::vector<std::string> errors;
        const auto description = assetmeta::MaterialResolver::Resolve(
            source, std::nullopt, *graph.program->m_desc,
            [&bound, &report](std::string_view path, core::MaterialTextureUsage usage) {
                return bound.Find(path, usage, report);
            },
            errors);
        for (const std::string& message : errors)
        {
            report.AddError(message);
        }
        if (!description)
        {
            continue;
        }
        bound.Require(source, *description);
        PendingMaterial pending;
        pending.path = graph.path;
        pending.source = relativePaths[i];
        pending.material = *description;
        pending.material.m_textures.clear();
        pending.textures = bound.Bind(*description);
        pending.shader = graph.program->m_desc;
        pending.program = std::make_shared<const core::GeneratedMaterialShader>(*graph.program);
        materials.push_back(std::move(pending));
    }
    report.SetContext({});
}

} // namespace reality::cooker
