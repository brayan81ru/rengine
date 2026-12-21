#pragma once

#include <string_view>

namespace reality::core
{

// Raw access to stderr. One implementation per OS in Private/Platform/<OS>.
class PlatformConsole
{
public:
    static void WriteError(std::string_view utf8) noexcept;
    static void FlushError() noexcept;
};

} // namespace reality::core
