#pragma once

#include <RealityCore/NodeGraph/INodeEmitter.h>

// An emitter written as a function, for the tests.
class TestNodeEmitter final : public reality::core::INodeEmitter
{
public:
    using Function = bool (*)(reality::core::NodeEmitContext& context);

    explicit TestNodeEmitter(Function function) noexcept
        : m_function(function)
    {
    }

    bool Emit(reality::core::NodeEmitContext& context) const override { return m_function(context); }

private:
    Function m_function;
};
