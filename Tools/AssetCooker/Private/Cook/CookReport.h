#pragma once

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

    bool HasErrors() const noexcept { return !m_errors.empty(); }
    const std::vector<std::string>& GetErrors() const noexcept { return m_errors; }
    const std::vector<std::string>& GetWarnings() const noexcept { return m_warnings; }

private:
    std::string Format(std::string_view message) const;

    std::string m_context;
    std::vector<std::string> m_errors;
    std::vector<std::string> m_warnings;
};

} // namespace reality::cooker
