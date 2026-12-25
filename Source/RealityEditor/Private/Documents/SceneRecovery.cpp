#include <RealityEditor/Documents/SceneRecovery.h>

#include "../EditorLogCategories.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Documents/SceneDocument.h>
#include <RealityEditor/Scene/SceneSession.h>

#include <memory>
#include <string>
#include <system_error>
#include <utility>

namespace reality::editor
{
namespace
{

core::CVar<std::int32_t> CVarInterval("sys.Editor.Recovery.Interval", 60,
                                      "Seconds between the recovery copies of a changed scene. 0: none.",
                                      core::CVarFlags::None, {.m_min = 0.0, .m_unit = "s"});

constexpr const char* kCopyName = "Recovery.rscene";
constexpr const char* kOriginalName = "Recovery.txt";

struct CopyData
{
    std::filesystem::path directory{};
    std::vector<std::byte> bytes{};
    std::string original{};
};

void WriteCopy(const CopyData& data)
{
    const std::filesystem::path marker = data.directory / kOriginalName;
    // The marker of another scene must not point to these bytes, even for a moment.
    if (core::FileSystem::ReadText(marker) != data.original)
    {
        std::error_code error;
        std::filesystem::remove(marker, error);
    }
    if (!core::FileSystem::WriteBinary(data.directory / kCopyName, data.bytes)
        || !core::FileSystem::WriteText(marker, data.original))
    {
        REALITY_LOG(LogEditor, Warning, "The recovery copy of the scene could not be written");
    }
}

} // namespace

SceneRecovery::SceneRecovery(SceneDocument& document, core::ThreadPool& workers, std::filesystem::path directory)
    : m_document(document)
    , m_workers(workers)
    , m_directory(std::move(directory))
{
}

SceneRecovery::~SceneRecovery()
{
    m_workers.Wait(m_write);
}

std::optional<SceneRecovery::Copy> SceneRecovery::Find() const
{
    if (m_directory.empty())
    {
        return std::nullopt;
    }
    const std::optional<std::string> original = core::FileSystem::ReadText(m_directory / kOriginalName);
    Copy copy{.file = m_directory / kCopyName};
    std::error_code error;
    if (!original || !std::filesystem::is_regular_file(copy.file, error))
    {
        return std::nullopt;
    }
    copy.original = core::Paths::FromUtf8(*original).value_or(std::filesystem::path());
    return copy;
}

void SceneRecovery::Update(double seconds)
{
    if (m_directory.empty())
    {
        return;
    }
    // Undone or saved: the copy of this run has nothing to recover. That of another run stays until there are changes.
    if (!m_document.IsModified())
    {
        m_elapsed = 0.0;
        if (m_copiedState != 0)
        {
            Discard();
        }
        return;
    }
    const std::int32_t interval = CVarInterval.Get();
    if (interval <= 0)
    {
        return;
    }
    m_elapsed += seconds;
    SceneEditState& state = m_document.GetState();
    const std::uint64_t stateId = state.GetHistory().GetStateId();
    if (m_elapsed < static_cast<double>(interval) || state.GetSession().IsEditing() || state.GetHistory().IsOpen()
        || !m_document.CanSave() || stateId == m_copiedState || !m_workers.IsComplete(m_write))
    {
        return;
    }
    m_elapsed = 0.0;
    std::string error;
    std::optional<std::vector<std::byte>> bytes = m_document.Serialize(error);
    if (!bytes)
    {
        REALITY_LOG(LogEditor, Warning, "No recovery copy: {}", error);
        return;
    }
    m_copiedState = stateId;
    auto data = std::make_unique<CopyData>();
    data->directory = m_directory;
    data->bytes = std::move(*bytes);
    data->original = core::Paths::ToUtf8(m_document.GetSession().GetFile()).value_or(std::string());
    m_write = m_workers.Submit([data = std::move(data)] { WriteCopy(*data); }, core::TaskPriority::Background);
}

void SceneRecovery::Discard()
{
    m_elapsed = 0.0;
    m_copiedState = 0;
    if (m_directory.empty())
    {
        return;
    }
    m_workers.Wait(m_write);
    std::error_code error;
    std::filesystem::remove(m_directory / kOriginalName, error);
    std::filesystem::remove(m_directory / kCopyName, error);
}

} // namespace reality::editor
