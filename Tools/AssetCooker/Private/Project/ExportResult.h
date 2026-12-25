#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>

namespace reality::cooker
{

// An export that succeeded.
struct ExportResult
{
    std::filesystem::path m_gameDirectory{}; // What is distributed: Builds/Demo/Sandbox or Builds/Demo/Sandbox.app.
    std::filesystem::path m_executable{}; // Absolute.
    std::size_t m_fileCount = 0;
    std::uint64_t m_byteCount = 0;
};

} // namespace reality::cooker
