#include "ScopedTempDirectory.h"

#include <RealityCore/Platform/Paths.h>

#include <chrono>
#include <string>
#include <system_error>

ScopedTempDirectory::ScopedTempDirectory()
{
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::string name = "reality C++ ñandú 日本 🎮 " + std::to_string(stamp);
    m_path = std::filesystem::temp_directory_path() / reality::core::Paths::FromUtf8(name).value();
    std::filesystem::create_directory(m_path);
}

ScopedTempDirectory::~ScopedTempDirectory()
{
    std::error_code error;
    std::filesystem::remove_all(m_path, error);
}
