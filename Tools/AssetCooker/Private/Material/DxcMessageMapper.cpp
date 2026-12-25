#include <Material/DxcMessageMapper.h>

#include <RealityAssetMeta/MaterialGraph/CompiledMaterialGraph.h>

#include <charconv>
#include <cstddef>
#include <string>

namespace reality::cooker
{

namespace
{

using Diagnostic = assetmeta::MaterialGraphDiagnostic;

struct Severity
{
    std::string_view m_marker{};
    Diagnostic::Severity m_severity = Diagnostic::Severity::Error;
};

// "<file>:<line>:<column>" split at its last two colons: a file of Windows has one of its own.
bool SplitPosition(std::string_view position, std::string_view& file, std::size_t& line)
{
    const std::size_t column = position.rfind(':');
    const std::size_t number = column == std::string_view::npos || column == 0 ? std::string_view::npos
                                                                               : position.rfind(':', column - 1);
    if (number == std::string_view::npos)
    {
        return false;
    }
    const std::string_view text = position.substr(number + 1, column - number - 1);
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), line);
    file = position.substr(0, number);
    return error == std::errc{} && end == text.data() + text.size();
}

bool IsSameFile(std::string_view path, std::string_view name)
{
    return path == name || (path.size() > name.size() && path.ends_with(name) &&
                            (path[path.size() - name.size() - 1] == '/' || path[path.size() - name.size() - 1] == '\\'));
}

} // namespace

std::vector<Diagnostic> DxcMessageMapper::Map(std::string_view output, std::string_view fileName,
                                              const assetmeta::CompiledMaterialGraph& graph)
{
    constexpr Severity kSeverities[] = {{": fatal error: ", Diagnostic::Severity::Error},
                                        {": error: ", Diagnostic::Severity::Error},
                                        {": warning: ", Diagnostic::Severity::Warning}};
    std::vector<Diagnostic> diagnostics;
    std::string_view rest = output;
    while (!rest.empty())
    {
        const std::size_t end = rest.find('\n');
        std::string_view text = rest.substr(0, end);
        rest.remove_prefix(end == std::string_view::npos ? rest.size() : end + 1);
        if (!text.empty() && text.back() == '\r')
        {
            text.remove_suffix(1);
        }
        for (const Severity& severity : kSeverities)
        {
            const std::size_t at = text.find(severity.m_marker);
            std::string_view file;
            std::size_t line = 0;
            if (at == std::string_view::npos || !SplitPosition(text.substr(0, at), file, line))
            {
                continue;
            }
            Diagnostic diagnostic;
            diagnostic.m_severity = severity.m_severity;
            diagnostic.m_message = text.substr(at + severity.m_marker.size());
            if (IsSameFile(file, fileName) && line >= 1 && line <= graph.m_lineNodes.size())
            {
                diagnostic.m_node = graph.m_lineNodes[line - 1];
            }
            if (diagnostic.m_node == core::NodeId{})
            {
                diagnostic.m_message = std::string(text.substr(0, at)) + ": " + diagnostic.m_message;
            }
            diagnostics.push_back(std::move(diagnostic));
            break;
        }
    }
    if (diagnostics.empty())
    {
        std::string all(output);
        for (char& c : all)
        {
            c = c == '\n' || c == '\r' ? ' ' : c;
        }
        diagnostics.push_back({Diagnostic::Severity::Error, {}, all.empty() ? "DXC failed" : std::move(all)});
    }
    return diagnostics;
}

} // namespace reality::cooker
