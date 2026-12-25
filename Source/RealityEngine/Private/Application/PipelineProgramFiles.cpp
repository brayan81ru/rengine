#include "Application/PipelineProgramFiles.h"

#include "Scene/SceneLog.h"

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/PipelineSetView.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/MaterialProgramList.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <optional>
#include <string>

namespace reality::engine
{
namespace
{

core::CVar<std::string> CVarRecordFile("r.Pipelines.RecordFile", "",
                                       "Text file to which the material programs that the pipeline set did not have are "
                                       "added when closing, such as ProjectSettings/Pipelines.txt.",
                                       core::CVarFlags::DevelopmentOnly);

std::string Name(const std::filesystem::path& file)
{
    return core::Paths::ToUtf8(file).value_or("?");
}

} // namespace

std::vector<core::MaterialProgramRef> PipelineProgramFiles::ReadSet(const std::filesystem::path& file)
{
    std::vector<core::MaterialProgramRef> programs;
    const std::optional<std::vector<std::byte>> contents = core::FileSystem::ReadBinary(file);
    core::AssetBuffer buffer = core::AssetBuffer::Allocate(contents ? contents->size() : 0);
    core::PipelineSetView view;
    if (!buffer.IsEmpty())
    {
        std::ranges::copy(*contents, buffer.GetBytes().begin());
    }
    if (buffer.IsEmpty()
        || core::PipelineSetView::Open(buffer.GetBytes(), view) != core::AssetReadResult::Success)
    {
        REALITY_LOG(LogScene, Warning,
                    "There is no readable pipeline list at {}: material programs are found out as they load", Name(file));
        return programs;
    }
    programs.reserve(view.GetPrograms().size());
    for (const core::PipelineSetProgram& program : view.GetPrograms())
    {
        core::MaterialProgramRef& ref = programs.emplace_back();
        ref.m_shader = view.GetString(program.m_shader);
        for (const core::MaterialOption& option : view.GetOptions(program))
        {
            ref.m_options.emplace(view.GetString(option.m_name), option.m_value);
        }
    }
    return programs;
}

void PipelineProgramFiles::Record(std::span<const core::MaterialProgramRef> programs)
{
#if !REALITY_SHIPPING
    const std::optional<std::filesystem::path> file = core::Paths::FromUtf8(CVarRecordFile.Get());
    if (programs.empty() || !file || file->empty())
    {
        return;
    }
    core::MaterialProgramList list;
    if (const std::optional<std::string> text = core::FileSystem::ReadText(*file))
    {
        std::string error;
        if (!list.Parse(*text, error))
        {
            REALITY_LOG(LogScene, Warning, "{} is not written, so that nothing in it is lost: {}", Name(*file), error);
            return;
        }
    }
    bool isChanged = false;
    for (const core::MaterialProgramRef& program : programs)
    {
        isChanged = list.Add(program) || isChanged;
    }
    const std::filesystem::path folder = file->parent_path();
    if (isChanged
        && ((!folder.empty() && !core::FileSystem::CreateDirectories(folder))
            || !core::FileSystem::WriteText(*file, list.Write())))
    {
        REALITY_LOG(LogScene, Warning, "The material programs could not be recorded in {}", Name(*file));
    }
#else
    static_cast<void>(programs);
#endif
}

} // namespace reality::engine
