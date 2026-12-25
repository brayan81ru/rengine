#pragma once

#include <RealityCore/NodeGraph/INodeEmitter.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>
#include <RealityCore/NodeGraph/NodeImplementationRegistry.h>
#include <RealityCore/NodeGraph/NodeType.h>

#include <functional>
#include <string>
#include <string_view>

namespace reality::assetmeta
{

// Adds each material node to the schema together with its emitter, so none can lack one, and makes their pins and
// properties with their metadata.
class MaterialNodeBuilder
{
public:
    using Emit = std::function<bool(core::NodeEmitContext&)>;

    MaterialNodeBuilder(core::NodeGraphSchema& schema,
                        core::NodeImplementationRegistry<core::INodeEmitter>& emitters) noexcept
        : m_schema(&schema)
        , m_emitters(&emitters)
    {
    }

    void Add(core::NodeType type, Emit emit);

    // family: empty if the node has no variants.
    static core::NodeType MakeNode(std::string name, std::string_view displayName, std::string_view category,
                                   std::string_view tooltip, std::string_view family = {},
                                   std::string_view variant = {});

    // value: monostate for a pin without constants.
    static core::PinDesc MakeInput(std::string name, std::string_view type, core::GraphValue value,
                                   std::string_view tooltip, std::string_view displayName = {});
    static core::PinDesc MakeOutput(std::string name, std::string_view type, std::string_view tooltip,
                                    std::string_view displayName = {});
    static core::NodePropertyDesc MakeProperty(std::string name, core::GraphValue value, std::string_view tooltip);

    // The limits of the constant of an input. A soft range only bounds the slider.
    static void SetRange(core::PinDesc& pin, double low, double high);
    static void SetSoftRange(core::PinDesc& pin, double low, double high);

    // A number of count components, all equal to value.
    static core::GraphValue MakeValue(int count, float value);

    // "Float", "Float2"... for 1 to 4 components.
    static std::string_view GetTypeName(int count) noexcept;

private:
    core::NodeGraphSchema* m_schema;
    core::NodeImplementationRegistry<core::INodeEmitter>* m_emitters;
};

} // namespace reality::assetmeta
