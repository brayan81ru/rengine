#pragma once

#include <Cook/CookReport.h>

#include <RealityCore/Material/MaterialProgramRef.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <cstddef>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace reality::cooker
{

// The material programs of a game, for its pipeline set: those of its cooked masters and those of
// ProjectSettings/Pipelines.txt. It takes them from the cooked bytes, so a result of the cache counts like a new one.
//
// What cannot be a program of the engine is left out with a warning that names it; with requirePrograms it is an error.
//
// Ownership: a run. registry and report must outlive it. Threads: one.
class PipelineProgramCollector
{
public:
    PipelineProgramCollector(const core::MaterialShaderRegistry& registry, CookReport& report,
                             bool requirePrograms = false);

    // A .rmat. An instance adds nothing: it has the program of its master.
    void AddMaterial(const std::string& path, std::span<const std::byte> bytes);

    // Those of a MaterialProgramList. A file that is not there adds nothing; one that cannot be read or parsed is an
    // error.
    void AddList(const std::filesystem::path& file);

    // From the most used by the materials, and then by shader and options.
    std::vector<core::MaterialProgramRef> GetPrograms() const;

    // Reports each compiled file of the programs that is not in the directory.
    void CheckShaders(const std::filesystem::path& directory) const;

private:
    // Adds to the uses of the program, with the default value of the options that it does not give. strict: an option
    // that the shader does not have leaves the program out, and otherwise only that option.
    void Add(const std::string& context, const core::MaterialProgramRef& given, std::size_t uses, bool strict);

    void Reject(const std::string& message) const; // A warning, or an error with m_requirePrograms.

    const core::MaterialShaderRegistry& m_registry;
    CookReport& m_report;
    bool m_requirePrograms;
    std::map<core::MaterialProgramRef, std::size_t> m_uses; // Materials that use each one.
};

} // namespace reality::cooker
