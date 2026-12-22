#include <RealityCore/NodeGraph/GraphProgram.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/NodeGraph/GraphProgramState.h>
#include <RealityCore/NodeGraph/GraphTopology.h>
#include <RealityCore/NodeGraph/NodeEvaluationContext.h>
#include <RealityCore/NodeGraph/NodeGraph.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>

#include "GraphProgramImpl.h"

#include <algorithm>
#include <string>
#include <unordered_map>

namespace reality::core
{
namespace
{

template <class Container>
std::uint32_t SizeOf(const Container& container) noexcept
{
    return static_cast<std::uint32_t>(container.size());
}

} // namespace

GraphProgram::GraphProgram(std::unique_ptr<const Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

GraphProgram::~GraphProgram() = default;
GraphProgram::GraphProgram(GraphProgram&&) noexcept = default;
GraphProgram& GraphProgram::operator=(GraphProgram&&) noexcept = default;

std::optional<GraphProgram> GraphProgram::Compile(const NodeGraph& graph, std::span<const NodeId> roots,
                                                  const NodeImplementationRegistry<INodeEvaluator>& evaluators,
                                                  GraphCompileError& error)
{
    error = {};
    const auto fail = [&error](GraphCompileResult result, NodeId node, std::string message)
    {
        error = GraphCompileError{result, node, std::move(message)};
        return std::nullopt;
    };
    for (const NodeId root : roots)
    {
        if (graph.FindNode(root) == nullptr)
        {
            return fail(GraphCompileResult::UnknownNode, root, "The requested node is not in the graph");
        }
    }

    const NodeGraphSchema& schema = graph.GetSchema();
    auto impl = std::make_unique<Impl>();
    std::unordered_map<std::uint32_t, std::uint32_t> firstSlots; // By node, of those already compiled.
    for (const NodeId id : GraphTopology::SortUpstream(graph, roots))
    {
        const GraphNode& node = *graph.FindNode(id);
        const NodeType& type = *node.m_type;
        if (type.m_isFlowNode)
        {
            return fail(GraphCompileResult::FlowNotSupported, id, "Flow node " + type.m_name);
        }

        Impl::Step step;
        step.m_node = id;
        step.m_evaluator = evaluators.Find(type);
        if (step.m_evaluator == nullptr)
        {
            return fail(GraphCompileResult::MissingImplementation, id, "No evaluator for " + type.m_name);
        }

        step.m_inputs = {SizeOf(impl->m_inputs), SizeOf(type.m_inputs)};
        step.m_conversions.m_first = SizeOf(impl->m_conversions);
        for (std::uint32_t input = 0; input < type.m_inputs.size(); ++input)
        {
            const PinDesc& pin = type.m_inputs[input];
            const PinType& pinType = *schema.FindPinType(pin.m_type);
            if (pinType.m_valueType == GraphValueType::None)
            {
                return fail(GraphCompileResult::MissingInput, id, "No values for " + type.m_name + "." + pin.m_name);
            }

            Impl::Range range{SizeOf(impl->m_sources), 0};
            for (const GraphConnection& connection : graph.GetIncoming(id, input))
            {
                const PinTypeId from =
                    graph.FindNode(connection.m_fromNode)->m_type->m_outputs[connection.m_output].m_type;
                Impl::Source source{firstSlots.at(connection.m_fromNode.m_value) + connection.m_output, false};
                const PinConversion* const conversion =
                    from != pin.m_type ? schema.FindConversion(from, pin.m_type) : nullptr;
                if (conversion != nullptr && conversion->m_convert != nullptr)
                {
                    const std::uint32_t slot = SizeOf(impl->m_slotTypes);
                    impl->m_slotTypes.push_back(pinType.m_valueType);
                    impl->m_conversions.push_back(
                        {conversion->m_convert, source.m_index, slot, pinType.m_valueType});
                    source.m_index = slot;
                }
                impl->m_sources.push_back(source);
            }
            if (SizeOf(impl->m_sources) == range.m_first)
            {
                impl->m_sources.push_back({SizeOf(impl->m_constants), true});
                impl->m_constants.push_back(node.m_inputValues[input]);
            }
            range.m_count = SizeOf(impl->m_sources) - range.m_first;
            impl->m_inputs.push_back(range);
        }
        step.m_conversions.m_count = SizeOf(impl->m_conversions) - step.m_conversions.m_first;

        step.m_properties = {SizeOf(impl->m_constants), SizeOf(node.m_properties)};
        impl->m_constants.insert(impl->m_constants.end(), node.m_properties.begin(), node.m_properties.end());

        step.m_outputs = {SizeOf(impl->m_slotTypes), SizeOf(type.m_outputs)};
        for (const PinDesc& pin : type.m_outputs)
        {
            const GraphValueType valueType = schema.FindPinType(pin.m_type)->m_valueType;
            if (valueType == GraphValueType::None)
            {
                return fail(GraphCompileResult::MissingInput, id, "No values for " + type.m_name + "." + pin.m_name);
            }
            impl->m_slotTypes.push_back(valueType);
        }
        firstSlots.emplace(id.m_value, step.m_outputs.m_first);
        impl->m_byNode.emplace_back(id, SizeOf(impl->m_steps));
        impl->m_steps.push_back(step);
    }
    std::sort(impl->m_byNode.begin(), impl->m_byNode.end());
    return GraphProgram(std::move(impl));
}

bool GraphProgram::Evaluate(GraphProgramState& state, void* userData) const
{
    state.m_values.resize(m_impl->m_slotTypes.size());
    state.m_failedNode = {};

    NodeEvaluationContext context(*this, state, userData);
    for (std::uint32_t index = 0; index < m_impl->m_steps.size(); ++index)
    {
        const Impl::Step& step = m_impl->m_steps[index];
        bool isValid = true;
        for (std::uint32_t offset = 0; offset < step.m_conversions.m_count; ++offset)
        {
            const Impl::Conversion& conversion = m_impl->m_conversions[step.m_conversions.m_first + offset];
            state.m_values[conversion.m_to] = conversion.m_convert(state.m_values[conversion.m_from]);
            const bool isConverted = GetGraphValueType(state.m_values[conversion.m_to]) == conversion.m_type;
            REALITY_ASSERT_MSG(isConverted, "A conversion returned a value of another type");
            isValid = isValid && isConverted;
        }
        // So that an output that is not set is detected.
        for (std::uint32_t offset = 0; offset < step.m_outputs.m_count; ++offset)
        {
            state.m_values[step.m_outputs.m_first + offset].emplace<std::monostate>();
        }

        context.m_step = index;
        isValid = isValid && step.m_evaluator->Evaluate(context) && !context.m_hasFailed;
        for (std::uint32_t offset = 0; isValid && offset < step.m_outputs.m_count; ++offset)
        {
            const bool isSet = state.m_values[step.m_outputs.m_first + offset].index() != 0;
            REALITY_ASSERT_MSG(isSet, "An evaluator did not set every output");
            isValid = isSet;
        }
        if (!isValid)
        {
            state.m_failedNode = step.m_node;
            return false;
        }
    }
    return true;
}

const GraphValue* GraphProgram::FindOutput(const GraphProgramState& state, NodeId node,
                                           std::uint32_t output) const noexcept
{
    const auto found = std::lower_bound(m_impl->m_byNode.begin(), m_impl->m_byNode.end(),
                                        std::pair(node, std::uint32_t{0}));
    // A state of another size was never evaluated with this program.
    if (state.m_failedNode || state.m_values.size() != m_impl->m_slotTypes.size() ||
        found == m_impl->m_byNode.end() || found->first != node)
    {
        return nullptr;
    }
    const Impl::Step& step = m_impl->m_steps[found->second];
    return output < step.m_outputs.m_count ? &state.m_values[step.m_outputs.m_first + output] : nullptr;
}

} // namespace reality::core
