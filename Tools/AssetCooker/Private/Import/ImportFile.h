#pragma once

#include <Cook/CookReport.h>
#include <Import/ImportSlot.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reality::cooker
{

// The file "<model>.rimport" next to an imported model: the material of each slot. See docs/formats/rimport.md.
// An editor reassigns a slot by reading it, changing the material of the slot and writing Write() back.
class ImportFile
{
public:
    static constexpr std::string_view kExtension = ".rimport";

    // The text is untrusted. Empty, with the reasons in the report, if it is not a valid import file.
    static std::optional<ImportFile> Read(std::span<const std::byte> text, CookReport& report);

    std::string Write() const;

    // The slot of a key, or nullptr.
    const ImportSlot* Find(const ImportSlotKey& key) const noexcept;

    std::vector<ImportSlot> slots; // With different keys.
};

} // namespace reality::cooker
