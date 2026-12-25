#pragma once

#include <RealityCore/Reflection/Metadata.h>

#include <string_view>

namespace reality::editor
{

// The values of the keys of core::PropertyMetadata. Stateless; safe from any thread while nobody writes the metadata.
class MetadataReader
{
public:
    MetadataReader() = delete;

    static bool GetFlag(const core::Metadata& metadata, std::string_view key) noexcept;
    static double GetNumber(const core::Metadata& metadata, std::string_view key, double missing) noexcept;

    // nullptr if there is none. Lives as long as the metadata.
    static const char* GetText(const core::Metadata& metadata, std::string_view key) noexcept;
};

} // namespace reality::editor
