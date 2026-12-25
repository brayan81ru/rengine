#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reality::cooker
{

// --create-metadata: writes the .rmeta that are missing, with the identity of their path, and moves the slots of the
// .rimport files into those of their models. Existing .rmeta are only changed to receive the slots.
class MetadataCreator
{
public:
    // The files written, relative to the source directory. Empty result, with the reasons in the report and nothing
    // written (unless writing itself fails), if something is not right.
    static std::optional<std::vector<std::string>> Create(const std::filesystem::path& sourceDirectory,
                                                          const CookSettings& settings, CookReport& report);
};

} // namespace reality::cooker
