#pragma once

#include <RealityAssetMeta/MaterialGraph/MaterialGraphDiagnostic.h>

#include <string_view>
#include <vector>

namespace reality::assetmeta
{
struct CompiledMaterialGraph;
}

namespace reality::cooker
{

// Gives each message of DXC the node of the graph that wrote the line: "<file>:<line>:<column>: error: <text>".
//
// Stateless. Threads: safe from any thread.
class DxcMessageMapper
{
public:
    DxcMessageMapper() = delete;

    // fileName: of the generated file, as DXC names it. A message of another file, or of a line without node, is of the whole
    // graph and keeps its position. Lines that are not messages, such as the source and its marker, are left out. Output that
    // has none is a single error with all of it: nothing that DXC says is lost. Never empty.
    static std::vector<assetmeta::MaterialGraphDiagnostic> Map(std::string_view output, std::string_view fileName,
                                                               const assetmeta::CompiledMaterialGraph& graph);
};

} // namespace reality::cooker
