#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace reality::engine
{

class LayerRegistry;

// The text of ProjectSettings/Layers.ini, a core::IniDocument with the number of each layer and its name:
//
//   [Layers]
//   0 = Default
//   3 = Water
//
// It is deployed with the game, whose code finds the layers by name. The names of the tags are not: see TagNames.
//
// Stateless. Threads: those of LayerRegistry.
class LayerFile
{
public:
    LayerFile() = delete;

    // Gives layers the names of the text. A wrong line (a layer that does not exist, a repeated name) is added to errors
    // and skipped.
    static void Read(std::string_view text, LayerRegistry& layers, std::vector<std::string>& errors);

    // Sorted by number, only the layers with a name.
    static std::string Write(const LayerRegistry& layers);
};

} // namespace reality::engine
