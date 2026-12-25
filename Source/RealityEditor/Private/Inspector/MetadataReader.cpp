#include "MetadataReader.h"

#include <string>
#include <variant>

namespace reality::editor
{

bool MetadataReader::GetFlag(const core::Metadata& metadata, std::string_view key) noexcept
{
    const auto found = metadata.find(key);
    const bool* const flag = found != metadata.end() ? std::get_if<bool>(&found->second) : nullptr;
    return flag != nullptr && *flag;
}

double MetadataReader::GetNumber(const core::Metadata& metadata, std::string_view key, double missing) noexcept
{
    const auto found = metadata.find(key);
    const double* const value = found != metadata.end() ? std::get_if<double>(&found->second) : nullptr;
    return value != nullptr ? *value : missing;
}

const char* MetadataReader::GetText(const core::Metadata& metadata, std::string_view key) noexcept
{
    const auto found = metadata.find(key);
    const std::string* const text = found != metadata.end() ? std::get_if<std::string>(&found->second) : nullptr;
    return text != nullptr ? text->c_str() : nullptr;
}

} // namespace reality::editor
