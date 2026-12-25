#pragma once

#include <RealityCore/NodeGraph/NodeId.h>

#include <cstdint>
#include <string>

namespace reality::assetmeta
{

// Something wrong in a material graph, found by MaterialGraphCompiler, by DXC or by the resolution of its textures.
struct MaterialGraphDiagnostic
{
    enum class Severity : std::uint8_t
    {
        Warning, // It is compiled anyway.
        Error, // The material stays as it was.
    };

    Severity m_severity = Severity::Error;
    core::NodeId m_node{}; // Where the editor shows it. No node: the whole graph.
    std::string m_message{}; // For the user, in English, in one line.

    friend bool operator==(const MaterialGraphDiagnostic&, const MaterialGraphDiagnostic&) = default;
};

} // namespace reality::assetmeta
