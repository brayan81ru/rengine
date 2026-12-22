#include <RealityCore/NodeGraph/NodeEmitContext.h>

#include <RealityCore/NodeGraph/GraphCodeSession.h>
#include <RealityCore/NodeGraph/NodeGraph.h>

#include "GraphCodeSessionImpl.h"

namespace reality::core
{

std::uint32_t NodeEmitContext::GetInputCount(std::uint32_t input) const noexcept
{
    if (input >= m_node->m_type->m_inputs.size())
    {
        return 0;
    }
    const std::size_t count = m_session->m_impl->m_graph->GetIncoming(m_node->m_id, input).size();
    return count != 0 ? static_cast<std::uint32_t>(count) : 1;
}

std::string NodeEmitContext::GetInput(std::uint32_t input, std::uint32_t index)
{
    return m_session->m_impl->GetInput(*m_node, input, index);
}

bool NodeEmitContext::IsConnected(std::uint32_t input) const noexcept
{
    return !m_session->m_impl->m_graph->GetIncoming(m_node->m_id, input).empty();
}

void NodeEmitContext::SetOutput(std::uint32_t output, std::string_view expression)
{
    m_session->m_impl->SetOutput(*m_node, output, expression, false);
}

void NodeEmitContext::SetOutputInline(std::uint32_t output, std::string_view expression)
{
    m_session->m_impl->SetOutput(*m_node, output, expression, true);
}

void NodeEmitContext::AddLine(std::string_view line)
{
    if (m_session->m_impl->CanContinue())
    {
        m_session->m_impl->AddBodyLine(line);
    }
}

void NodeEmitContext::AddPrelude(std::string_view key, std::string_view text)
{
    if (m_session->m_impl->CanContinue())
    {
        m_session->m_impl->AddPrelude(key, text);
    }
}

bool NodeEmitContext::Fail(std::string_view message)
{
    return m_session->m_impl->Fail(GraphCompileResult::NodeFailed, m_node->m_id, std::string(message));
}

void* NodeEmitContext::GetRawUserData() const noexcept
{
    return m_session->m_impl->m_userData;
}

} // namespace reality::core
