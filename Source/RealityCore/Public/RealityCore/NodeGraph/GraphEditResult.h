#pragma once

#include <cstdint>

namespace reality::core
{

// Result of changing a NodeGraph. Anything but Success leaves the graph as it was.
enum class GraphEditResult : std::uint8_t
{
    Success,
    UnknownNode, // No node with that id.
    UnknownPin, // Pin or property index out of range.
    IncompatibleTypes, // Pins without a conversion, or a value of another type.
    PinOccupied, // A Single pin that already has a connection. Disconnect it first.
    AlreadyConnected,
    NotConnected,
    WouldCreateCycle, // Of PinKind::Value connections. A node connected to itself is one.
};

} // namespace reality::core
