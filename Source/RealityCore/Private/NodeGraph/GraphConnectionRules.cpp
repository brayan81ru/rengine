#include "GraphConnectionRules.h"

#include <RealityCore/NodeGraph/GraphConnection.h>
#include <RealityCore/NodeGraph/GraphNode.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>

namespace reality::core
{

GraphEditResult GraphConnectionRules::CheckPinsExist(const GraphNode& from, const GraphNode& to,
                                                     const GraphConnection& connection) noexcept
{
    return connection.m_output < from.m_type->m_outputs.size() && connection.m_input < to.m_type->m_inputs.size()
               ? GraphEditResult::Success
               : GraphEditResult::UnknownPin;
}

bool GraphConnectionRules::AreCompatible(const NodeGraphSchema& schema, const GraphNode& from, const GraphNode& to,
                                         const GraphConnection& connection) noexcept
{
    return schema.IsCompatible(from.m_type->m_outputs[connection.m_output].m_type,
                               to.m_type->m_inputs[connection.m_input].m_type);
}

} // namespace reality::core
