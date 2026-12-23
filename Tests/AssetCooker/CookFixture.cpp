#include "CookFixture.h"

#include <Cook/CookRequest.h>
#include <Cook/Cooker.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <doctest/doctest.h>

using reality::core::FileSystem;
using reality::core::Paths;

namespace
{

std::string Join(const std::vector<std::string>& lines)
{
    std::string text;
    for (const std::string& line : lines)
    {
        text += line + "\n";
    }
    return text;
}

} // namespace

CookFixture::CookFixture()
{
    REQUIRE(FileSystem::CreateDirectories(GetSource()));
}

std::filesystem::path CookFixture::GetSource() const
{
    return m_directory.GetPath() / "source";
}

std::filesystem::path CookFixture::GetOutput() const
{
    return m_directory.GetPath() / "cooked";
}

void CookFixture::Write(std::string_view path, std::span<const std::byte> data) const
{
    const std::filesystem::path target = GetSource() / *Paths::FromUtf8(path);
    REQUIRE(FileSystem::CreateDirectories(target.parent_path()));
    REQUIRE(FileSystem::WriteBinary(target, data));
}

void CookFixture::Write(std::string_view path, std::string_view text) const
{
    Write(path, std::as_bytes(std::span(text.data(), text.size())));
}

bool CookFixture::Cook(const reality::cooker::CookSettings& settings,
                       const reality::core::MaterialShaderRegistry* shaders)
{
    m_report = {};
    reality::cooker::CookRequest request;
    request.sourceDirectory = GetSource();
    request.outputDirectory = GetOutput();
    return reality::cooker::Cooker::Run(request, settings, m_report, shaders);
}

std::string CookFixture::GetErrors() const
{
    return Join(m_report.GetErrors());
}

std::string CookFixture::GetWarnings() const
{
    return Join(m_report.GetWarnings());
}

std::map<std::string, std::vector<std::byte>> CookFixture::ReadOutput() const
{
    std::map<std::string, std::vector<std::byte>> files;
    if (!std::filesystem::exists(GetOutput()))
    {
        return files;
    }
    for (const auto& entry : std::filesystem::recursive_directory_iterator(GetOutput()))
    {
        if (entry.is_regular_file())
        {
            auto data = FileSystem::ReadBinary(entry.path());
            REQUIRE(data);
            files.emplace(*Paths::ToUtf8(entry.path().lexically_relative(GetOutput())), std::move(*data));
        }
    }
    return files;
}
