#pragma once

#include <Cook/CookReport.h>
#include <Import/ImportSlot.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace reality::cooker
{

// The file "<model>.rimport" that imported models had before their .rmeta. It is only read, by MetadataCreator, to move
// its slots there. See docs/formats/rimport.md.
class ImportFile
{
public:
    static constexpr std::string_view kExtension = ".rimport";

    // The text is untrusted. Empty, with the reasons in the report, if it is not a valid import file.
    static std::optional<ImportFile> Read(std::span<const std::byte> text, CookReport& report);

    std::vector<ImportSlot> slots; // With different keys.
};

} // namespace reality::cooker
