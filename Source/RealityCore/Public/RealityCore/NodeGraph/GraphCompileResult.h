#pragma once

#include <cstdint>

namespace reality::core
{

enum class GraphCompileResult : std::uint8_t
{
    Success,
    UnknownNode, // A requested node that is not in the graph.
    MissingImplementation, // The backend does not support the node type.
    MissingInput, // An unconnected input without constants, whose value was requested.
    UnsupportedValue, // The language has no literal for a constant.
    UnsupportedConversion, // The language cannot convert between two pin types that the schema allows.
    FlowNotSupported, // A flow node in a GraphProgram.
    ValueNotAvailable, // Needs the output of a flow node that did not run before, or that ran in a closed scope.
    NodeFailed, // Reported by the implementation of the node, or it left a used output unset.
    PreludeConflict, // The same key with two different texts.
    UnbalancedScope,
};

} // namespace reality::core
