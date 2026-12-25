#include <RealityEditor/Deploy/GameExport.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformProcess.h>

#include <atomic>
#include <exception>
#include <mutex>
#include <string_view>
#include <utility>

namespace reality::editor
{
namespace
{

std::string Utf8(const std::filesystem::path& path)
{
    return core::Paths::ToUtf8(path).value_or("?");
}

// The rest of a line after its prefix (ExportCommandLine). Empty if it does not have it.
std::optional<std::string> Take(std::string_view line, std::string_view prefix)
{
    if (!line.starts_with(prefix))
    {
        return std::nullopt;
    }
    return std::string(line.substr(prefix.size()));
}

} // namespace

struct GameExport::Running
{
    std::atomic<bool> m_isCancelled{false};
    std::atomic<bool> m_isDone{false};
    mutable std::mutex m_mutex{}; // Of m_stage.
    std::string m_stage{};
    GameExportResult m_result{}; // Of the thread until m_isDone.
};

GameExport::GameExport(GameExportDesc desc)
    : m_desc(std::move(desc))
{
}

GameExport::~GameExport()
{
    Cancel();
    if (m_thread.joinable())
    {
        m_thread.join();
    }
}

void GameExport::Start(std::string profile, std::filesystem::path output)
{
    REALITY_ASSERT(!IsBusy());
    std::vector<std::string> arguments{"--export",        "--project",     Utf8(m_desc.m_project), "--library",
                                       Utf8(m_desc.m_library), "--profile", profile};
    if (!output.empty())
    {
        arguments.emplace_back("--output");
        arguments.push_back(Utf8(output));
    }
    m_running = std::make_shared<Running>();
    m_running->m_result.m_profile = std::move(profile);
    m_running->m_stage = "Starting";
    m_started = std::chrono::steady_clock::now();
    m_thread = std::thread([running = m_running, cooker = m_desc.m_cooker, timeout = m_desc.m_timeout,
                            command = std::move(arguments)] {
        GameExportResult& result = running->m_result;
        try
        {
            std::string last;
            core::ProcessRunOptions options;
            options.m_timeout = timeout;
            options.m_isCancelled = &running->m_isCancelled;
            options.m_onLine = [&running, &result, &last](std::string_view line) {
                if (auto stage = Take(line, "export: "))
                {
                    const std::lock_guard lock(running->m_mutex);
                    running->m_stage = std::move(*stage);
                }
                else if (auto warning = Take(line, "warning: "))
                {
                    result.m_warnings.push_back(std::move(*warning));
                }
                else if (auto message = Take(line, "error: "))
                {
                    result.m_errors.push_back(std::move(*message));
                }
                else if (const auto executable = Take(line, "exported: "))
                {
                    result.m_executable = core::Paths::FromUtf8(*executable).value_or(std::filesystem::path());
                }
                if (!line.empty())
                {
                    last = line;
                }
            };
            const core::ProcessResult run = core::PlatformProcess::Run(cooker, command, options);
            const bool isExported =
                run.status == core::ProcessStatus::Exited && run.exitCode == 0 && !result.m_executable.empty();
            result.m_isCancelled = run.status == core::ProcessStatus::Cancelled;
            if (!isExported)
            {
                result.m_executable.clear();
            }
            if (run.status == core::ProcessStatus::NotStarted)
            {
                result.m_errors.push_back("AssetCooker cannot be run (" + Utf8(cooker) + "): " + run.output);
            }
            else if (run.status == core::ProcessStatus::TimedOut)
            {
                result.m_errors.emplace_back("The export took too long and was stopped "
                                             "(sys.Editor.Export.TimeoutSeconds)");
            }
            else if (!isExported && !result.m_isCancelled && result.m_errors.empty())
            {
                result.m_errors.push_back("AssetCooker failed with code " + std::to_string(run.exitCode) + ": " + last);
            }
        }
        catch (const std::exception& exception)
        {
            result.m_errors.push_back(std::string("Unexpected failure: ") + exception.what());
        }
        running->m_isDone = true;
    });
}

void GameExport::Cancel()
{
    if (m_running)
    {
        m_running->m_isCancelled = true;
    }
}

std::optional<GameExportResult> GameExport::Update()
{
    if (!m_running || !m_running->m_isDone)
    {
        return std::nullopt;
    }
    m_thread.join();
    std::optional<GameExportResult> result = std::move(m_running->m_result);
    m_running.reset();
    return result;
}

CookProgress GameExport::GetProgress() const
{
    if (!m_running)
    {
        return {};
    }
    const auto seconds =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - m_started).count();
    std::string stage;
    {
        const std::lock_guard lock(m_running->m_mutex);
        stage = m_running->m_stage;
    }
    CookProgress progress;
    progress.m_isActive = true;
    // m_profile is written before the thread starts, and only read by it.
    progress.m_title = "Exporting " + m_running->m_result.m_profile;
    progress.m_detail = stage + " (" + std::to_string(seconds) + " s)";
    progress.m_total = 1;
    return progress;
}

} // namespace reality::editor
