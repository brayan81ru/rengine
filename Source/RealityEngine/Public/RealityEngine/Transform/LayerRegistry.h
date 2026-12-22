#pragma once

#include <RealityEngine/Transform/LayerMask.h>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace reality::engine
{

// Names of the layers of a project. Only for people: components and files have the numbers.
//
// Layer 0, the one of new objects, is called "Default" from the start. The others have no name.
//
// Ownership: the application, which passes it by reference to whoever needs names.
// Threads: written on the Game Thread before others read it; const functions are then safe from any thread.
class LayerRegistry
{
public:
    LayerRegistry();

    // An empty name removes it. Names are case-sensitive. false, and nothing changes, if another layer has that
    // name or the layer does not exist.
    [[nodiscard]] bool SetName(std::uint8_t layer, std::string_view name);

    // Empty if it has none or does not exist. Valid until the next SetName of that layer.
    std::string_view GetName(std::uint8_t layer) const noexcept;

    std::optional<std::uint8_t> Find(std::string_view name) const noexcept;

    // Unknown names are logged as a warning and add nothing.
    LayerMask GetMask(std::span<const std::string_view> names) const;

private:
    std::array<std::string, LayerMask::kLayerCount> m_names;
};

} // namespace reality::engine
