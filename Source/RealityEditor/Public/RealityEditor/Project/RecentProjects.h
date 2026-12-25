#pragma once

#include <RealityEditor/Project/RecentProject.h>

#include <cstddef>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reality::editor
{

// The projects that the user opened, the last one first, and the samples that the build offers
// (<executable>/SampleProjects.ini). In the data folder of the user, as a core::IniDocument with a section per project.
//
// A project that is missing stays: its disk may not be connected. Only the user removes it.
//
// Ownership: whoever shows it or opens a project; there is no global one. If two editors write the file, the last one wins.
// Threads: one at a time. Read and Write do not touch the disk.
class RecentProjects
{
public:
    static constexpr std::string_view kFileName = "RecentProjects.ini";
    static constexpr std::string_view kSamplesFileName = "SampleProjects.ini";
    static constexpr std::size_t kMaxCount = 20;

    // Wrong sections are skipped.
    static RecentProjects Read(std::string_view text);
    std::string Write() const;

    std::span<const RecentProject> GetProjects() const noexcept { return m_projects; }

    // To the front, without repeating the root: the paths are compared as the platform does. The oldest ones above kMaxCount
    // are forgotten.
    void Add(RecentProject project);
    void Remove(const std::filesystem::path& root);

private:
    std::vector<RecentProject> m_projects;
};

} // namespace reality::editor
