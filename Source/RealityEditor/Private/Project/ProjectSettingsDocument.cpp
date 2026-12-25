#include <RealityEditor/Project/ProjectSettingsDocument.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/CVarText.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Config/IniDocument.h>
#include <RealityCore/Project/ProjectFile.h>
#include <RealityEditor/Commands/ValueChangeCommand.h>
#include <RealityEditor/Project/EditorProject.h>
#include <RealityEngine/Transform/LayerFile.h>
#include <RealityEngine/Transform/LayerRegistry.h>
#include <RealityEngine/Transform/TagNames.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <variant>

namespace reality::editor
{
namespace
{

constexpr std::string_view kCVarSection = "CVars";

// Sorted and without repeated ones.
void Normalize(std::vector<std::string>& tags)
{
    std::ranges::sort(tags);
    const auto repeated = std::ranges::unique(tags);
    tags.erase(repeated.begin(), repeated.end());
}

std::size_t ByteSizeOf(const std::vector<std::string>& tags) noexcept
{
    std::size_t size = 0;
    for (const std::string& tag : tags)
    {
        size += sizeof(tag) + tag.size();
    }
    return size;
}

} // namespace

ProjectSettingsDocument::ProjectSettingsDocument(EditorProject& project, core::CVarRegistry& cvars)
    : m_project(project)
    , m_cvars(cvars)
    , m_projectFile(project.GetLayout().GetProjectFile())
    , m_configFile(project.GetLayout().GetConfigFile())
    , m_layersFile(project.GetLayout().GetLayersFile())
    , m_tagsFile(project.GetLayout().GetTagsFile())
    , m_source(cvars, m_data)
{
}

std::unique_ptr<ProjectSettingsDocument> ProjectSettingsDocument::Open(EditorProject& project,
                                                                       core::CVarRegistry& cvars,
                                                                       std::vector<std::string>& errors)
{
    std::unique_ptr<ProjectSettingsDocument> document(new ProjectSettingsDocument(project, cvars));
    bool isRead = true;
    for (SettingsTextFile* const file : {&document->m_projectFile, &document->m_configFile, &document->m_layersFile,
                                         &document->m_tagsFile})
    {
        std::string error;
        if (!file->Read(error))
        {
            errors.push_back(std::move(error));
            isRead = false;
        }
    }
    if (!isRead)
    {
        return nullptr;
    }
    ProjectSettingsData& data = document->m_data;
    std::string reason;
    const auto descriptor = core::ProjectFile::Read(document->m_projectFile.GetText(), reason);
    if (!descriptor)
    {
        errors.push_back(std::move(reason));
        return nullptr;
    }
    data.m_name = descriptor->m_name;

    engine::LayerRegistry layers;
    std::vector<std::string> ignored; // EditorProject already logged them.
    engine::LayerFile::Read(document->m_layersFile.GetText(), layers, ignored);
    for (std::size_t i = 0; i < data.m_layers.size(); ++i)
    {
        data.m_layers[i] = layers.GetName(static_cast<std::uint8_t>(i));
    }

    engine::TagNames tags;
    tags.Read(document->m_tagsFile.GetText());
    for (const std::string_view tag : tags.GetAll())
    {
        data.m_tags.emplace_back(tag);
    }
    Normalize(data.m_tags);

    for (const auto& [name, text] : core::IniDocument::Parse(document->m_configFile.GetText()).GetEntries(kCVarSection))
    {
        const core::ICVar* const cvar = cvars.Find(name);
        if (cvar == nullptr)
        {
            continue;
        }
        if (auto value = core::CVarText::Parse(cvar->GetType(), text))
        {
            data.m_cvars.insert_or_assign(name, std::move(*value));
        }
    }
    document->m_saved = data;
    return document;
}

bool ProjectSettingsDocument::AddTag(std::string_view name)
{
    if (name.empty() || name.find_first_of("\r\n") != std::string_view::npos
        || std::ranges::find(m_data.m_tags, name) != m_data.m_tags.end())
    {
        return false;
    }
    m_session.Finish();
    std::vector<std::string> before = m_data.m_tags;
    m_data.m_tags.emplace_back(name);
    Normalize(m_data.m_tags);
    const std::size_t size = ByteSizeOf(before);
    m_history.Push("Add Tag " + std::string(name),
                   std::make_unique<ValueChangeCommand<std::vector<std::string>>>(m_data.m_tags, std::move(before),
                                                                                  size));
    return true;
}

bool ProjectSettingsDocument::RemoveTag(std::string_view name)
{
    const auto found = std::ranges::find(m_data.m_tags, name);
    if (found == m_data.m_tags.end())
    {
        return false;
    }
    m_session.Finish();
    std::vector<std::string> before = m_data.m_tags;
    const std::string label = "Remove Tag " + std::string(name); // name may be of the element that goes away.
    m_data.m_tags.erase(found);
    const std::size_t size = ByteSizeOf(before);
    m_history.Push(label, std::make_unique<ValueChangeCommand<std::vector<std::string>>>(m_data.m_tags,
                                                                                         std::move(before), size));
    return true;
}

bool ProjectSettingsDocument::SetCVar(std::string_view name, const std::optional<core::CVarValue>& value)
{
    const core::ICVar* const cvar = m_cvars.Find(name);
    if (cvar == nullptr)
    {
        return false;
    }
    if (value)
    {
        const float* const real = std::get_if<float>(&*value);
        if (value->index() != static_cast<std::size_t>(cvar->GetType()) || (real != nullptr && !std::isfinite(*real)))
        {
            return false;
        }
    }
    const auto found = m_data.m_cvars.find(name);
    const bool isOverridden = found != m_data.m_cvars.end();
    if (value ? isOverridden && found->second == *value : !isOverridden)
    {
        return false;
    }
    m_session.Finish();
    auto before = m_data.m_cvars;
    if (value)
    {
        m_data.m_cvars.insert_or_assign(std::string(name), *value);
    }
    else
    {
        m_data.m_cvars.erase(found);
    }
    const std::size_t size = before.size() * (sizeof(core::CVarValue) + 64);
    m_history.Push("Edit " + std::string(name),
                   std::make_unique<ValueChangeCommand<std::map<std::string, core::CVarValue, std::less<>>>>(
                       m_data.m_cvars, std::move(before), size));
    return true;
}

bool ProjectSettingsDocument::HasChangedOnDisk() const
{
    return m_projectFile.HasChangedOnDisk() || m_configFile.HasChangedOnDisk() || m_layersFile.HasChangedOnDisk()
        || m_tagsFile.HasChangedOnDisk();
}

bool ProjectSettingsDocument::Apply(std::vector<std::string>& errors)
{
    m_session.Finish();
    if (m_project.IsReadOnly())
    {
        errors.emplace_back("The project is open as read only");
        return false;
    }
    const bool isProjectChanged = m_data.m_name != m_saved.m_name;
    const bool isConfigChanged = m_data.m_cvars != m_saved.m_cvars;
    const bool areLayersChanged = m_data.m_layers != m_saved.m_layers;
    const bool areTagsChanged = m_data.m_tags != m_saved.m_tags;

    // All or nothing, before the first write.
    const std::pair<bool, const SettingsTextFile*> files[] = {{isProjectChanged, &m_projectFile},
                                                              {isConfigChanged, &m_configFile},
                                                              {areLayersChanged, &m_layersFile},
                                                              {areTagsChanged, &m_tagsFile}};
    for (const auto& [isChanged, file] : files)
    {
        if (isChanged && file->HasChangedOnDisk())
        {
            errors.push_back(file->GetPath().filename().string()
                             + " was changed on disk: nothing is written. Revert to read it again.");
        }
    }
    if (!errors.empty())
    {
        return false;
    }

    std::string error;
    const auto write = [&errors, &error](SettingsTextFile& file, const std::string& text) {
        const bool isWritten = file.Write(text, error);
        if (!isWritten)
        {
            errors.push_back(error);
        }
        return isWritten;
    };

    if (isProjectChanged)
    {
        core::ProjectDescriptor descriptor = m_project.GetDescriptor();
        descriptor.m_name = m_data.m_name;
        if (write(m_projectFile, core::ProjectFile::Write(descriptor, m_projectFile.GetText())))
        {
            m_saved.m_name = m_data.m_name;
            m_project.ReloadDescriptor();
        }
    }
    if (isConfigChanged)
    {
        // Only the lines of what changed.
        core::IniDocument document = core::IniDocument::Parse(m_configFile.GetText());
        std::vector<std::string> removed;
        std::vector<std::string> changed;
        for (const auto& [name, value] : m_saved.m_cvars)
        {
            if (!m_data.m_cvars.contains(name))
            {
                document.Remove(kCVarSection, name);
                removed.push_back(name);
            }
        }
        for (const auto& [name, value] : m_data.m_cvars)
        {
            const auto saved = m_saved.m_cvars.find(name);
            if (saved == m_saved.m_cvars.end() || saved->second != value)
            {
                document.Set(kCVarSection, name, core::CVarText::Format(value));
                changed.push_back(name);
            }
        }
        if (write(m_configFile, document.ToText()))
        {
            m_saved.m_cvars = m_data.m_cvars;
            for (const std::string& name : removed)
            {
                static_cast<void>(m_cvars.Clear(name, core::CVarLayer::Project));
            }
            for (const std::string& name : changed)
            {
                static_cast<void>(m_cvars.Set(name, m_data.m_cvars.at(name), core::CVarLayer::Project));
            }
        }
    }
    if (areLayersChanged)
    {
        engine::LayerRegistry layers;
        static_cast<void>(layers.SetName(0, {}));
        for (std::size_t i = 0; i < m_data.m_layers.size(); ++i)
        {
            static_cast<void>(layers.SetName(static_cast<std::uint8_t>(i), m_data.m_layers[i]));
        }
        if (write(m_layersFile, engine::LayerFile::Write(layers, m_layersFile.GetText())))
        {
            m_saved.m_layers = m_data.m_layers;
            m_project.ReloadLayers();
        }
    }
    if (areTagsChanged)
    {
        std::vector<std::string> merged = m_data.m_tags;
        // Those that the inspector of the scene added meanwhile; those removed here were in the file.
        for (const std::string_view tag : m_project.GetTags().GetAll())
        {
            if (std::ranges::find(m_saved.m_tags, tag) == m_saved.m_tags.end())
            {
                merged.emplace_back(tag);
            }
        }
        Normalize(merged);
        engine::TagNames tags;
        for (const std::string& tag : merged)
        {
            static_cast<void>(tags.Add(tag));
        }
        if (write(m_tagsFile, tags.Write()))
        {
            m_data.m_tags = merged;
            m_saved.m_tags = std::move(merged);
            m_project.ReloadTags();
        }
    }
    return errors.empty();
}

} // namespace reality::editor
