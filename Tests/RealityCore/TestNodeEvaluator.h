#pragma once

#include <RealityCore/NodeGraph/INodeEvaluator.h>

// An evaluator written as a function, for the tests.
class TestNodeEvaluator final : public reality::core::INodeEvaluator
{
public:
    using Function = bool (*)(reality::core::NodeEvaluationContext& context);

    explicit TestNodeEvaluator(Function function) noexcept
        : m_function(function)
    {
    }

    bool Evaluate(reality::core::NodeEvaluationContext& context) const override { return m_function(context); }

private:
    Function m_function;
};
