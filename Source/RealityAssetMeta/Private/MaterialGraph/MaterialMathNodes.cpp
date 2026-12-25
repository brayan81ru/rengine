#include "MaterialMathNodes.h"

#include "MaterialNodeBuilder.h"

#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/NodeGraph/NodeEmitContext.h>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace reality::assetmeta
{

namespace
{

struct Input
{
    std::string_view m_name{};
    float m_default = 0.0f;
    std::string_view m_tooltip{};
};

struct Operation
{
    std::string_view m_name{};
    std::string_view m_displayName{};
    std::string_view m_tooltip{};
    std::string_view m_code{}; // $0, $1 and $2 are the inputs.
    std::vector<Input> m_inputs{};
};

constexpr std::string_view kDivide = "MaterialGraphDivide";

std::string Substitute(std::string_view code, const std::vector<std::string>& inputs)
{
    std::string result;
    for (std::size_t i = 0; i < code.size(); ++i)
    {
        if (code[i] == '$' && i + 1 < code.size())
        {
            result += inputs[static_cast<std::size_t>(code[++i] - '0')];
        }
        else
        {
            result += code[i];
        }
    }
    return result;
}

// A divisor near zero is moved away from it: an infinity or a NaN in the G-buffer spreads through the post process.
void AddDividePrelude(core::NodeEmitContext& context, std::string_view type)
{
    std::string hlslType(type);
    hlslType[0] = 'f';
    const std::string text = hlslType + " " + std::string(kDivide) + "(" + hlslType + " a, " + hlslType +
                             " b)\n{\n    return a / (b + (1.0 - step(1e-6, abs(b))) * 2e-6);\n}\n";
    context.AddPrelude("Divide." + hlslType, text);
}

} // namespace

void MaterialMathNodes::Register(MaterialNodeBuilder& builder)
{
    const std::array operations{
        Operation{"Add", "Add", "A + B.", "$0 + $1", {{"A", 0.0f, "First term."}, {"B", 0.0f, "Second term."}}},
        Operation{"Subtract", "Subtract", "A - B.", "$0 - $1",
                  {{"A", 0.0f, "Value to subtract from."}, {"B", 0.0f, "Value subtracted."}}},
        Operation{"Multiply", "Multiply", "A * B, component by component.", "$0 * $1",
                  {{"A", 1.0f, "First factor."}, {"B", 1.0f, "Second factor."}}},
        Operation{"Divide", "Divide", "A / B. A divisor near zero is moved away from it.", "MaterialGraphDivide($0, $1)",
                  {{"A", 1.0f, "Dividend."}, {"B", 1.0f, "Divisor."}}},
        Operation{"Lerp", "Lerp", "Linear interpolation from A to B by T.", "lerp($0, $1, $2)",
                  {{"A", 0.0f, "Value at 0."}, {"B", 1.0f, "Value at 1."}, {"T", 0.5f, "Interpolation factor."}}},
        Operation{"OneMinus", "One Minus", "1 - A.", "1.0 - $0", {{"A", 0.0f, "Value."}}},
        Operation{"Saturate", "Saturate", "Clamps to [0, 1].", "saturate($0)", {{"A", 0.0f, "Value."}}},
        Operation{"Power", "Power", "Base raised to Exponent. The base is clamped to a positive value.",
                  "pow(max($0, 1e-6), $1)", {{"Base", 1.0f, "Base."}, {"Exponent", 2.0f, "Exponent."}}},
    };

    for (const Operation& operation : operations)
    {
        for (int count = 1; count <= 4; ++count)
        {
            const std::string_view type = MaterialNodeBuilder::GetTypeName(count);
            const std::string family = "Math." + std::string(operation.m_name);
            core::NodeType node = MaterialNodeBuilder::MakeNode(family + "." + std::string(type),
                                                                operation.m_displayName, "Math", operation.m_tooltip,
                                                                family, type);
            for (const Input& input : operation.m_inputs)
            {
                node.m_inputs.push_back(MaterialNodeBuilder::MakeInput(
                    std::string(input.m_name), type, MaterialNodeBuilder::MakeValue(count, input.m_default),
                    input.m_tooltip));
            }
            node.m_outputs.push_back(MaterialNodeBuilder::MakeOutput("Result", type, "Result."));

            const std::size_t inputCount = operation.m_inputs.size();
            builder.Add(std::move(node),
                        [code = operation.m_code, inputCount, type](core::NodeEmitContext& context) {
                            std::vector<std::string> inputs;
                            for (std::uint32_t i = 0; i < inputCount; ++i)
                            {
                                inputs.push_back(context.GetInput(i));
                            }
                            if (code.starts_with(kDivide))
                            {
                                AddDividePrelude(context, type);
                            }
                            context.SetOutput(0, Substitute(code, inputs));
                            return true;
                        });
        }
    }

    core::NodeType tiling = MaterialNodeBuilder::MakeNode("UV.TilingOffset", "Tiling And Offset", "UV",
                                                          "Scales and moves texture coordinates.");
    tiling.m_inputs.push_back(MaterialNodeBuilder::MakeInput(
        "UV", MaterialNodeLibrary::kFloat2, glm::vec2(0.0f), "Coordinates. Unconnected: the first set of the mesh."));
    tiling.m_inputs.push_back(MaterialNodeBuilder::MakeInput("Tiling", MaterialNodeLibrary::kFloat2, glm::vec2(1.0f),
                                                             "How many times the texture repeats."));
    tiling.m_inputs.push_back(
        MaterialNodeBuilder::MakeInput("Offset", MaterialNodeLibrary::kFloat2, glm::vec2(0.0f), "Displacement."));
    tiling.m_outputs.push_back(
        MaterialNodeBuilder::MakeOutput("UV", MaterialNodeLibrary::kFloat2, "The new coordinates."));
    builder.Add(std::move(tiling), [](core::NodeEmitContext& context) {
        const std::string uv = context.IsConnected(0) ? context.GetInput(0) : std::string("input.texCoords.xy");
        const std::string scale = context.GetInput(1);
        const std::string offset = context.GetInput(2);
        context.SetOutput(0, uv + " * " + scale + " + " + offset);
        return true;
    });
}

} // namespace reality::assetmeta
