#pragma once

#include <RealityAssetMeta/MaterialGraph/MaterialGraphSource.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::assetmeta
{

class MaterialNodeLibrary;

// The text of a .rmatgraph. As MaterialSourceFile, it does not touch the disk.
//
// Stateless. Threads: safe from any thread.
class MaterialGraphFile
{
public:
    MaterialGraphFile() = delete;

    static constexpr std::string_view kExtension = ".rmatgraph";
    static constexpr int kVersion = 1; // Of the text. The nodes have their own (core::NodeType::m_version).

    // The text is untrusted. Empty, with the reasons added to errors, if it is not strict JSON, has an unknown or repeated
    // key, a value of the wrong kind, a newer version, an unknown node, a connection that core::NodeGraph rejects, or
    // annotations that are not valid. A graph that is well written but cannot be compiled is read.
    static std::optional<MaterialGraphSource> Read(std::string_view text, const MaterialNodeLibrary& library,
                                                   std::vector<std::string>& errors);

    // Always the same text for the same content: order of docs/formats/rmatgraph.md, nodes by id, four spaces, LF. Reading it
    // gives an equal source. The values that a node has as its type defines are left out.
    static std::string Write(const MaterialGraphSource& source);
};

} // namespace reality::assetmeta
