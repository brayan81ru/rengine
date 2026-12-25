#include <RealityEditor/Documents/SceneDocument.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneData.h>
#include <RealityEngine/Serialization/SceneSaver.h>
#include <RealityEngine/Serialization/SceneSerializer.h>

namespace reality::editor
{

bool SceneDocument::IsModified() const noexcept
{
    return m_state.GetHistory().IsModified() || m_state.GetSession().IsEditing();
}

bool SceneDocument::HasFile() const noexcept
{
    return !m_session.GetFile().empty();
}

bool SceneDocument::CanSave() const noexcept
{
    return m_session.GetStatus() != SceneSessionStatus::Opening;
}

std::optional<std::vector<std::byte>> SceneDocument::Serialize(std::string& error)
{
    const engine::SceneContext context = m_session.GetContext();
    engine::SceneData data;
    if (!engine::SceneSaver(context).Save(data).IsSuccess())
    {
        error = "The scene has content that cannot be saved.";
        return std::nullopt;
    }
    return engine::SceneSerializer(context.types).Write(data, core::AssetType::Scene);
}

std::string SceneDocument::Save(const std::filesystem::path& file)
{
    if (!CanSave())
    {
        return "Another scene is being opened.";
    }
    m_state.GetSession().Finish();
    std::string error;
    const std::optional<std::vector<std::byte>> bytes = Serialize(error);
    if (!bytes)
    {
        return error;
    }
    if (!core::FileSystem::WriteBinary(file, *bytes))
    {
        return "Cannot write " + core::Paths::ToUtf8(file).value_or("?")
            + ". Check that the folder exists and that the file is not read only or in use.";
    }
    m_session.SetFile(file);
    m_state.GetHistory().MarkSaved();
    return {};
}

} // namespace reality::editor
