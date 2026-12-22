#pragma once

#include <RealityCore/NodeGraph/NodeGraph.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>

#include <string_view>

// A small family of graphs for the tests, with values, conversions and flow.
class TestGraphSchema
{
public:
    // The frozen schema shared by the tests.
    static const reality::core::NodeGraphSchema& Get();

    // A new node of that type.
    static reality::core::NodeId Add(reality::core::NodeGraph& graph, std::string_view type);

    // Connects two pins by name and returns the result.
    static reality::core::GraphEditResult Connect(reality::core::NodeGraph& graph, reality::core::NodeId from,
                                                  std::string_view output, reality::core::NodeId to,
                                                  std::string_view input);
};
