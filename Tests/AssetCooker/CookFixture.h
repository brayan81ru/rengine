#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>

#include <RealityCore/Material/MaterialShaderRegistry.h>

#include "ScopedTempDirectory.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// A temporary source and output directory, and what was found in the last cook.
class CookFixture
{
public:
    CookFixture();

    std::filesystem::path GetSource() const;
    std::filesystem::path GetOutput() const;

    // Paths are relative to the source directory, UTF-8 with '/'.
    void Write(std::string_view path, std::span<const std::byte> data) const;
    void Write(std::string_view path, std::string_view text) const;

    bool Cook(const reality::cooker::CookSettings& settings = {},
              const reality::core::MaterialShaderRegistry* shaders = nullptr);

    // All the errors or warnings of the last cook, one per line.
    std::string GetErrors() const;
    std::string GetWarnings() const;

    // Every file of the output directory, by its relative path.
    std::map<std::string, std::vector<std::byte>> ReadOutput() const;

private:
    ScopedTempDirectory m_directory;
    reality::cooker::CookReport m_report;
};
