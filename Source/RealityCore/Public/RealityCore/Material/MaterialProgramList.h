#pragma once

#include <RealityCore/Material/MaterialProgramRef.h>

#include <set>
#include <string>
#include <string_view>

namespace reality::core
{

// Text file with material programs, such as ProjectSettings/Pipelines.txt: those that no cooked material has, because code
// or a script creates them. A recording of a session in development writes it, and the cooker adds it to the pipeline set.
//
//   # Recorded with r.Pipelines.RecordFile.
//   Core_PBR
//   Foliage WIND=1 QUALITY=2
//
// One for each line, in UTF-8, sorted, so that two people can merge their changes: the name of the shader and its options,
// separated by spaces. '#' starts a comment. A name with spaces goes in double quotes.
//
// A value type. Threads: any, one at a time.
class MaterialProgramList
{
public:
    // Adds those of the text. false, with the number of the line and the reason in error, if one is not valid; then the list
    // does not change. A shader that does not exist is valid here.
    [[nodiscard]] bool Parse(std::string_view text, std::string& error);

    // true if it was not there.
    bool Add(MaterialProgramRef program);

    std::string Write() const; // Sorted, one for each line. The comments of what was parsed are lost.

    const std::set<MaterialProgramRef>& GetPrograms() const noexcept { return m_programs; }

private:
    std::set<MaterialProgramRef> m_programs;
};

} // namespace reality::core
