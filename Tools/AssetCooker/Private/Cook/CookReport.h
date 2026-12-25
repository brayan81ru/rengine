#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace reality::cooker
{

// Errors and warnings of a run, in the order they happened. Any error makes the run fail.
class CookReport
{
public:
    // Name of the source that the next messages are about. Empty: none.
    void SetContext(std::string context);

    void AddError(std::string_view message);
    void AddWarning(std::string_view message);

    // Whether a result of the cache was reused or had to be cooked.
    void AddCacheResult(bool isReused) noexcept { ++(isReused ? m_reused : m_cooked); }
    std::size_t GetReusedCount() const noexcept { return m_reused; }
    std::size_t GetCookedCount() const noexcept { return m_cooked; }

    bool HasErrors() const noexcept { return !m_errors.empty(); }
    const std::vector<std::string>& GetErrors() const noexcept { return m_errors; }
    const std::vector<std::string>& GetWarnings() const noexcept { return m_warnings; }

private:
    std::string Format(std::string_view message) const;

    std::string m_context;
    std::vector<std::string> m_errors;
    std::vector<std::string> m_warnings;
    std::size_t m_reused = 0;
    std::size_t m_cooked = 0;
};

} // namespace reality::cooker
