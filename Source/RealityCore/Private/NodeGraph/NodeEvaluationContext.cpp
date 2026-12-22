#include <RealityCore/NodeGraph/NodeEvaluationContext.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/NodeGraph/GraphProgram.h>
#include <RealityCore/NodeGraph/GraphProgramState.h>

#include "GraphProgramImpl.h"

#include <utility>

namespace reality::core
{
namespace
{

// What a wrong index gives, after the assert.
const GraphValue kNoValue;

} // namespace

NodeEvaluationContext::NodeEvaluationContext(const GraphProgram& program, GraphProgramState& state,
                                             void* userData) noexcept
    : m_program(&program)
    , m_state(&state)
    , m_userData(userData)
{
}

NodeId NodeEvaluationContext::GetNodeId() const noexcept
{
    return m_program->m_impl->m_steps[m_step].m_node;
}

std::uint32_t NodeEvaluationContext::GetInputCount(std::uint32_t input) const noexcept
{
    const GraphProgram::Impl& impl = *m_program->m_impl;
    const GraphProgram::Impl::Range inputs = impl.m_steps[m_step].m_inputs;
    REALITY_ASSERT_MSG(input < inputs.m_count, "The input does not exist");
    return input < inputs.m_count ? impl.m_inputs[inputs.m_first + input].m_count : 0;
}

const GraphValue& NodeEvaluationContext::GetInput(std::uint32_t input, std::uint32_t index) const noexcept
{
    const GraphProgram::Impl& impl = *m_program->m_impl;
    const bool isValid = index < GetInputCount(input);
    REALITY_ASSERT_MSG(isValid, "The value of the input does not exist");
    if (!isValid)
    {
        return kNoValue;
    }
    const GraphProgram::Impl::Range range = impl.m_inputs[impl.m_steps[m_step].m_inputs.m_first + input];
    const GraphProgram::Impl::Source source = impl.m_sources[range.m_first + index];
    return source.m_isConstant ? impl.m_constants[source.m_index] : m_state->m_values[source.m_index];
}

bool NodeEvaluationContext::IsConnected(std::uint32_t input) const noexcept
{
    const GraphProgram::Impl& impl = *m_program->m_impl;
    if (GetInputCount(input) == 0)
    {
        return false;
    }
    const GraphProgram::Impl::Range range = impl.m_inputs[impl.m_steps[m_step].m_inputs.m_first + input];
    return !impl.m_sources[range.m_first].m_isConstant;
}

const GraphValue& NodeEvaluationContext::GetProperty(std::uint32_t property) const noexcept
{
    const GraphProgram::Impl& impl = *m_program->m_impl;
    const GraphProgram::Impl::Range properties = impl.m_steps[m_step].m_properties;
    REALITY_ASSERT_MSG(property < properties.m_count, "The property does not exist");
    return property < properties.m_count ? impl.m_constants[properties.m_first + property] : kNoValue;
}

void NodeEvaluationContext::SetOutput(std::uint32_t output, GraphValue value)
{
    const GraphProgram::Impl& impl = *m_program->m_impl;
    const GraphProgram::Impl::Range outputs = impl.m_steps[m_step].m_outputs;
    const bool isValid = output < outputs.m_count &&
                         GetGraphValueType(value) == impl.m_slotTypes[outputs.m_first + output];
    REALITY_ASSERT_MSG(isValid, "The output does not exist or the value has another type");
    if (isValid)
    {
        m_state->m_values[outputs.m_first + output] = std::move(value);
    }
    else
    {
        m_hasFailed = true;
    }
}

} // namespace reality::core
