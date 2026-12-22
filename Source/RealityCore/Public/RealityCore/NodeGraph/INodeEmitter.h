#pragma once

namespace reality::core
{

class NodeEmitContext;

// Writes the code of a node type, in the language of the module that implements it.
//
// Immutable and shared by every node of the type, in every graph and thread: what belongs to one generation, such as
// the list of textures of a material, goes in the user data of the session.
class INodeEmitter
{
public:
    virtual ~INodeEmitter() = default;

    // Must set the outputs that some other node uses. Returns false if it cannot be written, preferably after
    // NodeEmitContext::Fail. The code must depend only on the context.
    [[nodiscard]] virtual bool Emit(NodeEmitContext& context) const = 0;
};

} // namespace reality::core
