#include <RealityEditor/MaterialGraph/GraphShaderJob.h>

#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformProcess.h>

#include <atomic>
#include <charconv>
#include <cstddef>
#include <functional>
#include <string_view>
#include <system_error>
#include <utility>

namespace reality::editor
{

using assetmeta::MaterialGraphDiagnostic;

struct GraphShaderJob::Running
{
    std::atomic<bool> m_isDone{false};
    std::uint64_t m_request = 0;
    std::filesystem::path m_output{};
    core::ProcessResult m_process{};
    std::string m_error{}; // Before the process, such as a file that cannot be written.
};

GraphShaderJob::GraphShaderJob(GraphShaderJobDesc desc)
    : m_desc(std::move(desc))
{
}

GraphShaderJob::~GraphShaderJob()
{
    if (m_thread.joinable())
    {
        m_thread.detach(); // It only has what is its own.
    }
}

std::uint64_t GraphShaderJob::Request(std::string source, std::string name)
{
    m_pending = Input{++m_lastRequest, std::move(source), std::move(name)};
    return m_lastRequest;
}

std::optional<GraphShaderJob::Result> GraphShaderJob::Update()
{
    std::optional<Result> result;
    if (m_running && m_running->m_isDone.load())
    {
        m_thread.join();
        result.emplace();
        result->m_request = m_running->m_request;
        std::string failure = std::move(m_running->m_error);
        const core::ProcessResult& process = m_running->m_process;
        // "graph-error <node id> <message>" and "graph-warning ...", see GraphPreviewCommand.
        std::string_view rest = process.output;
        while (!rest.empty())
        {
            const std::size_t end = rest.find('\n');
            std::string_view line = rest.substr(0, end);
            rest.remove_prefix(end == std::string_view::npos ? rest.size() : end + 1);
            if (line.ends_with('\r'))
            {
                line.remove_suffix(1);
            }
            const bool isError = line.starts_with("graph-error ");
            if (isError || line.starts_with("graph-warning "))
            {
                line.remove_prefix(line.find(' ') + 1);
                std::uint32_t node = 0;
                const auto parsed = std::from_chars(line.data(), line.data() + line.size(), node);
                line.remove_prefix(static_cast<std::size_t>(parsed.ptr - line.data()));
                if (line.starts_with(' '))
                {
                    line.remove_prefix(1);
                }
                result->m_diagnostics.push_back(
                    {isError ? MaterialGraphDiagnostic::Severity::Error : MaterialGraphDiagnostic::Severity::Warning,
                     core::NodeId{node}, std::string(line)});
            }
            else if (line.starts_with("AssetCooker: ") && failure.empty())
            {
                failure = line.substr(13);
            }
        }
        if (failure.empty() && process.status == core::ProcessStatus::NotStarted)
        {
            failure = "AssetCooker cannot be run: " + process.output;
        }
        if (failure.empty() && process.status == core::ProcessStatus::TimedOut)
        {
            failure = "Compiling took too long and was stopped (sys.Editor.MaterialGraph.CompileTimeout)";
        }
        if (failure.empty() && process.status == core::ProcessStatus::Exited && process.exitCode == 0)
        {
            const auto bytes = core::FileSystem::ReadBinary(m_running->m_output);
            core::MaterialView view;
            if (bytes && core::MaterialView::Open(*bytes, view) == core::AssetReadResult::Success)
            {
                result->m_shader = core::GeneratedMaterialShader::Read(view, *m_desc.m_shaders, failure);
            }
            else
            {
                failure = "The compiled material cannot be read";
            }
        }
        const bool hasError = [&result] {
            for (const MaterialGraphDiagnostic& diagnostic : result->m_diagnostics)
            {
                if (diagnostic.m_severity == MaterialGraphDiagnostic::Severity::Error)
                {
                    return true;
                }
            }
            return false;
        }();
        if (!result->m_shader && !hasError)
        {
            result->m_diagnostics.push_back({MaterialGraphDiagnostic::Severity::Error,
                                             {},
                                             failure.empty() ? std::string("The shader could not be compiled")
                                                             : failure});
        }
        std::error_code ignored;
        std::filesystem::remove(m_running->m_output, ignored);
        m_running.reset();
    }
    if (!m_running && m_pending)
    {
        auto running = std::make_shared<Running>();
        running->m_request = m_pending->m_request;
        // Several tabs share the folder.
        static std::atomic<std::uint64_t> s_file{0};
        const std::string stem = "Preview" + std::to_string(s_file.fetch_add(1));
        const std::filesystem::path graph = m_desc.m_workDirectory / (stem + ".rmatgraph");
        running->m_output = m_desc.m_workDirectory / (stem + ".rmat");
        m_running = running;
        Input input = std::move(*m_pending);
        m_pending.reset();
        m_thread = std::thread([running, graph, cooker = m_desc.m_cooker, cache = m_desc.m_cacheDirectory,
                                timeout = m_desc.m_timeout, input = std::move(input)] {
            const auto utf8 = [](const std::filesystem::path& path) {
                return core::Paths::ToUtf8(path).value_or(std::string());
            };
            if (cooker.empty())
            {
                running->m_error = "There is no AssetCooker: changes of the code are not previewed";
            }
            else if (!core::FileSystem::CreateDirectories(graph.parent_path())
                     || !core::FileSystem::WriteText(graph, input.m_source))
            {
                running->m_error = "The graph cannot be written in the Library of the project";
            }
            else
            {
                const std::vector<std::string> arguments{
                    "--compile-graph", utf8(graph),           "--name",         input.m_name,
                    "--output",        utf8(running->m_output), "--shader-cache", utf8(cache)};
                running->m_process = core::PlatformProcess::Run(cooker, arguments, timeout);
                std::error_code ignored;
                std::filesystem::remove(graph, ignored);
            }
            running->m_isDone.store(true);
        });
    }
    return result;
}

} // namespace reality::editor
