#include <RealityEditor/Import/CookQueue.h>

#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformProcess.h>
#include <RealityEditor/Import/CookWorkspace.h>
#include <RealityEditor/Import/ImportPlanner.h>

#include <atomic>
#include <span>
#include <exception>
#include <string_view>
#include <system_error>
#include <utility>

namespace reality::editor
{
namespace
{

namespace fs = std::filesystem;

std::string Utf8(const fs::path& path)
{
    return core::Paths::ToUtf8(path).value_or("?");
}

// Runs the cooker. false, with what it says in result, if it fails.
bool RunCooker(const CookQueueDesc& desc, const std::vector<std::string>& arguments, CookResult& result)
{
    const core::ProcessResult run = core::PlatformProcess::Run(desc.m_cooker, arguments, desc.m_timeout);
    std::string_view rest = run.output;
    std::string last;
    const std::size_t before = result.m_errors.size();
    while (!rest.empty())
    {
        const std::size_t end = rest.find('\n');
        std::string_view line = rest.substr(0, end);
        rest.remove_prefix(end == std::string_view::npos ? rest.size() : end + 1);
        if (line.ends_with('\r'))
        {
            line.remove_suffix(1);
        }
        if (line.starts_with("error: ") || line.starts_with("AssetCooker: "))
        {
            result.m_errors.emplace_back(line.substr(line.find(' ') + 1));
        }
        else if (line.starts_with("cache: "))
        {
            result.m_summary = line;
        }
        if (!line.empty())
        {
            last = line;
        }
    }
    if (run.status == core::ProcessStatus::Exited && run.exitCode == 0)
    {
        return true;
    }
    if (run.status == core::ProcessStatus::NotStarted)
    {
        result.m_errors.push_back("AssetCooker cannot be run (" + Utf8(desc.m_cooker) + "): " + run.output);
    }
    else if (run.status == core::ProcessStatus::TimedOut)
    {
        result.m_errors.emplace_back("AssetCooker took too long and was stopped (sys.Editor.Cook.TimeoutSeconds)");
    }
    else if (result.m_errors.size() == before)
    {
        result.m_errors.push_back("AssetCooker failed with code " + std::to_string(run.exitCode) + ": " + last);
    }
    return false;
}

// Writes the .rmeta of a model of the staging folder in the root that has the model.
std::string CopyMeta(const fs::path& staging, std::span<const fs::path> roots, const std::string& model)
{
    const auto source = core::Paths::FromUtf8(model);
    const auto meta = core::Paths::FromUtf8(model + ".rmeta");
    std::error_code error;
    for (auto root = roots.rbegin(); source && meta && root != roots.rend(); ++root)
    {
        if (!fs::exists(*root / *source, error))
        {
            continue;
        }
        fs::copy_file(staging / *meta, *root / *meta, fs::copy_options::overwrite_existing, error);
        return error ? "Cannot write " + model + ".rmeta: " + error.message() : std::string();
    }
    return model + " is not in the project";
}

} // namespace

struct CookQueue::Running
{
    std::atomic<bool> m_isDone{false};
    CookResult m_result{};
};

CookQueue::CookQueue(CookQueueDesc desc, std::string profile)
    : m_desc(std::move(desc))
    , m_profile(std::move(profile))
{
}

CookQueue::~CookQueue()
{
    if (!m_thread.joinable())
    {
        return;
    }
    if (m_running && !m_running->m_isDone)
    {
        m_thread.detach(); // It only uses its own copies, and its output is not current until it ends.
    }
    else
    {
        m_thread.join();
    }
}

void CookQueue::Import(std::vector<fs::path> files, std::string folder)
{
    if (!files.empty())
    {
        m_pending.push_back({std::move(files), std::move(folder), {}});
    }
}

void CookQueue::Cook()
{
    if (m_pending.empty())
    {
        m_pending.push_back({});
    }
}

void CookQueue::ExtractMaterials(std::string model)
{
    if (!model.empty())
    {
        m_pending.push_back({{}, {}, std::move(model)});
    }
}

void CookQueue::SetProfile(const std::string& profile)
{
    if (profile != m_profile)
    {
        m_profile = profile;
        Cook();
    }
}

CookResult CookQueue::Run(const CookQueueDesc& desc, const std::string& profile, const Job& job)
{
    CookResult result;
    result.m_isImport = !job.m_files.empty();
    const std::vector<fs::path> roots = CookWorkspace::CookedRoots(desc.m_roots);
    const fs::path staging = desc.m_workDirectory / "Source";
    const auto fail = [&result](std::string reason) {
        result.m_errors.push_back(std::move(reason));
        return result;
    };
    if (roots.empty())
    {
        return fail("There is no source folder of the project");
    }
    if (std::string reason = CookWorkspace::Sync(roots, staging); !reason.empty())
    {
        return fail(std::move(reason));
    }
    if (result.m_isImport)
    {
        ImportPlan plan = ImportPlanner::Plan(job.m_files, job.m_folder, staging, desc.m_maxImportBytes);
        if (!plan.m_errors.empty())
        {
            result.m_errors = std::move(plan.m_errors);
            return result;
        }
        for (const ImportFileCopy& copy : plan.m_copies)
        {
            const fs::path target = staging / core::Paths::FromUtf8(copy.m_target).value_or(fs::path());
            std::error_code error;
            fs::create_directories(target.parent_path(), error);
            if (!fs::copy_file(copy.m_source, target, error))
            {
                return fail("Cannot copy " + Utf8(copy.m_source) + ": " + error.message());
            }
        }
        for (const std::string& model : plan.m_models)
        {
            if (!RunCooker(desc, {"--source", Utf8(staging), "--import", model}, result))
            {
                return result;
            }
        }
        if (!RunCooker(desc, {"--source", Utf8(staging), "--create-metadata"}, result))
        {
            return result;
        }
        result.m_assets = std::move(plan.m_assets);
    }
    if (!job.m_model.empty()
        && (!RunCooker(desc, {"--source", Utf8(staging), "--import", job.m_model}, result)
            || !RunCooker(desc, {"--source", Utf8(staging), "--create-metadata"}, result)))
    {
        return result;
    }
    // The cooker takes the policy from the root of the sources: that of a project is copied there for the cook.
    const fs::path policy = staging / "Assets.rcook";
    std::error_code missing;
    const bool hasPolicy = !desc.m_policyFile.empty() && fs::exists(desc.m_policyFile, missing);
    if (hasPolicy && !fs::copy_file(desc.m_policyFile, policy, fs::copy_options::overwrite_existing, missing))
    {
        return fail("Cannot copy Assets.rcook: " + missing.message());
    }
    const CookedState next = CookWorkspace::Next(desc.m_workDirectory, profile);
    std::vector<std::string> arguments{"--source", Utf8(staging), "--output", Utf8(next.m_directory), "--cache",
                                       Utf8(desc.m_workDirectory / "Cache"), "--index", Utf8(next.m_indexFile),
                                       profile.empty() ? "--platform" : "--profile",
                                       profile.empty() ? desc.m_platform : profile};
    if (!desc.m_shaderCache.empty())
    {
        arguments.insert(arguments.end(), {"--shader-cache", Utf8(desc.m_shaderCache)});
    }
    // The content that the engine gives every project, next to its cooker.
    const fs::path content = desc.m_cooker.parent_path() / "Content";
    if (fs::is_directory(content, missing))
    {
        arguments.insert(arguments.end(), {"--engine-content", Utf8(content)});
    }
    if (!RunCooker(desc, arguments, result))
    {
        return result;
    }
    if (hasPolicy)
    {
        fs::remove(policy, missing); // Not a file of an import.
    }
    if (!job.m_model.empty())
    {
        // Its .rmeta is not a new file: it is written next to the model. Before the new ones, which then leave it.
        if (std::string reason = CopyMeta(staging, roots, job.m_model); !reason.empty())
        {
            return fail(std::move(reason));
        }
    }
    if (result.m_isImport || !job.m_model.empty())
    {
        if (std::string reason = CookWorkspace::CopyNewFiles(staging, roots); !reason.empty())
        {
            return fail(std::move(reason));
        }
    }
    if (!CookWorkspace::SetCurrent(desc.m_workDirectory, next, roots))
    {
        return fail("Cannot write in " + Utf8(desc.m_workDirectory));
    }
    result.m_cooked = next;
    return result;
}

std::optional<CookResult> CookQueue::Update(bool mayStart)
{
    std::optional<CookResult> finished;
    if (m_running && m_running->m_isDone)
    {
        m_thread.join();
        finished = std::move(m_running->m_result);
        m_running.reset();
        ++m_completed;
    }
    if (!m_running && !m_pending.empty() && mayStart)
    {
        Job job = std::move(m_pending.front());
        m_pending.pop_front();
        m_title = !job.m_model.empty() ? "Extracting the materials of " + job.m_model
            : job.m_files.empty() ? "Cooking assets"
            : job.m_files.size() == 1 ? "Importing " + Utf8(job.m_files.front().filename())
                                      : "Importing " + std::to_string(job.m_files.size()) + " items";
        m_started = std::chrono::steady_clock::now();
        m_running = std::make_shared<Running>();
        m_thread = std::thread(
            [running = m_running, desc = m_desc, profile = m_profile, work = std::move(job)] {
                try
                {
                    running->m_result = Run(desc, profile, work);
                }
                catch (const std::exception& exception)
                {
                    running->m_result.m_isImport = !work.m_files.empty();
                    running->m_result.m_errors.push_back(std::string("Unexpected failure: ") + exception.what());
                }
                running->m_isDone = true;
            });
    }
    if (!IsBusy())
    {
        m_completed = 0;
    }
    return finished;
}

CookProgress CookQueue::GetProgress() const
{
    if (!IsBusy())
    {
        return {};
    }
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - m_started);
    std::string detail = "For " + (m_profile.empty() ? m_desc.m_platform : "profile " + m_profile);
    if (m_running)
    {
        detail += "  -  " + std::to_string(seconds.count()) + " s";
    }
    return {true, m_title, std::move(detail), m_completed, m_completed + m_pending.size() + (m_running ? 1 : 0)};
}

} // namespace reality::editor
