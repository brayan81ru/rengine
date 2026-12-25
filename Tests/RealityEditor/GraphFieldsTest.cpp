// Tickets E.20b and E.20d: the values on the nodes, and the curves and gradients.
#include "TestGraphSchema.h"
#include "WidgetDriver.h"

#include <RealityCore/CurveParams/ColorGradient.h>
#include <RealityCore/CurveParams/CurveParamTypes.h>
#include <RealityCore/NodeGraph/AnnotatedGraph.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Commands/UndoHistory.h>
#include <RealityEditor/Inspector/CurveDrawer.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/InspectorRegistry.h>
#include <RealityEditor/Inspector/StandardInspectors.h>
#include <RealityEditor/NodeGraph/GraphFragment.h>
#include <RealityEditor/NodeGraph/INodeGraphDocument.h>
#include <RealityEditor/NodeGraph/NodeGraphCanvas.h>
#include <RealityEditor/NodeGraph/NodePropertySource.h>
#include <RealityEditor/Properties/PropertyAddress.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditorUI/Widgets/CurveField.h>
#include <RealityEditorUI/Widgets/GradientField.h>

#include <algorithm>
#include <memory>
#include <vector>

using namespace reality;
using namespace reality::editor;

namespace
{

const core::NodeGraphSchema& CurveSchema()
{
    static const std::unique_ptr<core::NodeGraphSchema> schema = [] {
        auto result = std::make_unique<core::NodeGraphSchema>();
        result->AddPinType({"Float", core::PinKind::Value, core::GraphValueType::Float});
        core::NodeType curve;
        curve.m_name = "Curve";
        curve.m_properties = {{"Curve", core::GraphObject{}, {}, "CurveFloat"},
                              {"Gradient", core::GraphObject{}, {}, "ColorGradient"},
                              {"Plain", core::GraphObject{}}};
        result->AddNodeType(std::move(curve));
        result->Freeze();
        return result;
    }();
    return *schema;
}

struct Types
{
    Types()
    {
        core::CurveParamTypes::Register(registry);
        registry.Freeze();
    }
    core::TypeRegistry registry{};
};

core::ParameterCurve<float> Ramp()
{
    core::ParameterCurve<float> curve;
    CHECK(curve.SetKeys({{0.0f, 0.0f}, {0.5f, 0.8f}, {1.0f, 0.25f}}));
    return curve;
}

} // namespace

TEST_CASE("Curve field: a node property is edited by the drawer, and dragging a key is one step of undo")
{
    WidgetDriver driver;
    Types types;
    core::AnnotatedGraph content{CurveSchema()};
    const core::NodeId node = content.m_graph.AddNode(*CurveSchema().FindNodeType("Curve"));
    NodePropertySource source(types.registry, content);

    // Only what says what it holds can be edited.
    CHECK(source.Describe({"Curve", "Property.Curve"}));
    CHECK(source.Describe({"Curve", "Property.Gradient"}));
    CHECK_FALSE(source.Describe({"Curve", "Property.Plain"}));

    UndoHistory history;
    PropertyEditSession session(history);
    const PropertyHandle property(source, {PropertyObject{node.m_value}}, {"Curve", "Property.Curve"});
    {
        PropertyValue value = property.Read().m_value;
        *value.Get<core::ParameterCurve<float>>() = Ramp();
        REQUIRE(session.SetOnce(property, value) == PropertyWriteResult::Success);
    }
    const std::size_t stored = std::get<core::GraphObject>(content.m_graph.FindNode(node)->m_properties[0])
                                   .m_archive.size();
    CHECK(stored > 0);

    core::ParameterCurve<float> shown;
    driver.Show([&] {
        PropertyReading reading = property.Read();
        auto* const curve = reading.m_value.Get<core::ParameterCurve<float>>();
        const editorui::EditResult result = editorui::CurveField::Draw("##Curve", *curve, ImVec2(400.0f, 200.0f));
        static_cast<void>(session.Apply(property, result, reading.m_value));
        shown = *curve;
        return result;
    });

    // The middle key: found where its color is drawn would depend on the theme, so the mouse sweeps for it.
    const std::size_t steps = history.GetStateId();
    bool isMoved = false;
    for (float y = driver.min.y; y < driver.max.y && !isMoved; y += 6.0f)
    {
        const ImVec2 at(driver.min.x + 200.0f, y);
        driver.Drag(at, ImVec2(at.x + 40.0f, at.y + 20.0f));
        driver.Steps();
        isMoved = property.Read().m_value.Get<core::ParameterCurve<float>>()->GetKeys()[1].m_time != 0.5f;
    }
    REQUIRE(isMoved);
    CHECK(history.GetStateId() != steps);
    const float moved = property.Read().m_value.Get<core::ParameterCurve<float>>()->GetKeys()[1].m_time;
    CHECK(moved > 0.5f);
    CHECK(moved < 1.0f);
    REQUIRE(history.Undo());
    CHECK(property.Read().m_value.Get<core::ParameterCurve<float>>()->GetKeys()[1].m_time == 0.5f);
    REQUIRE(history.Redo());
    CHECK(property.Read().m_value.Get<core::ParameterCurve<float>>()->GetKeys()[1].m_time == moved);
}

TEST_CASE("Curve field: the line that is drawn is the evaluation of Core")
{
    WidgetDriver driver;
    const core::ParameterCurve<float> curve = Ramp();
    std::vector<ImVec2> line;
    driver.Frame([&] {
        ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(900.0f, 700.0f));
        ImGui::Begin("Test");
        ImDrawList& drawList = *ImGui::GetWindowDrawList();
        drawList.Flags = ImDrawListFlags_None; // Each segment is then a quad around its two points.
        const int first = drawList.VtxBuffer.Size;
        editorui::CurveField::DrawPreview(drawList, ImVec2(20.0f, 40.0f), ImVec2(320.0f, 240.0f), curve);
        const ImU32 color = ImGui::ColorConvertFloat4ToU32(driver.theme.GetPalette().accent);
        for (int i = first; i + 3 < drawList.VtxBuffer.Size; ++i)
        {
            if (drawList.VtxBuffer[i].col == color)
            {
                const ImVec2 a = drawList.VtxBuffer[i].pos;
                const ImVec2 b = drawList.VtxBuffer[i + 3].pos;
                line.emplace_back((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
                i += 3;
            }
        }
        ImGui::End();
    });
    REQUIRE(line.size() > 100);
    // The value at time 0 is the lowest and the one at 0.5 the highest: they give the scale of the plot.
    const auto [highest, lowest] = std::ranges::minmax(line, {}, [](const ImVec2& p) { return p.y; });
    const float left = line.front().x;
    const float right = 318.0f;
    for (std::size_t i = 0; i < line.size(); i += 7)
    {
        const float time = (line[i].x - left) / (right - left);
        const float value = (lowest.y - line[i].y) / (lowest.y - highest.y) * 0.8f;
        CHECK(value == doctest::Approx(curve.Evaluate(time)).epsilon(0.02));
    }
}

TEST_CASE("Gradient field: adding a key with a double click is one edit")
{
    WidgetDriver driver;
    core::ColorGradient gradient;
    CHECK(gradient.m_color.SetKeys({{0.0f, glm::vec3(1.0f, 0.0f, 0.0f)}, {1.0f, glm::vec3(0.0f, 0.0f, 1.0f)}}));
    driver.Show([&] { return editorui::GradientField::Draw("##Gradient", gradient, 400.0f); });
    ImGui::GetIO().DeltaTime = 0.02f;
    const ImVec2 at(driver.min.x + 200.0f, driver.min.y + 30.0f);
    driver.Click(at);
    driver.MouseDown();
    driver.MouseUp();
    driver.Steps();
    CHECK(gradient.m_color.GetKeys().size() == 3);
    CHECK(driver.caller.changed >= 1);
    CHECK_FALSE(driver.caller.isOpen);
}

namespace
{

class FieldDocument final : public INodeGraphDocument
{
public:
    const core::AnnotatedGraph& GetContent() const noexcept override { return m_content; }
    core::AnnotatedGraph& BeginEdit(std::string) override
    {
        m_isEditing = true;
        return m_content;
    }
    void CommitEdit() override { m_isEditing = false; }
    void CancelEdit() override { m_isEditing = false; }
    bool IsEditing() const noexcept override { return m_isEditing; }
    bool IsUnique(const core::NodeType&) const noexcept override { return false; }
    std::string GetSubtitle(core::NodeId) const override { return {}; }

    core::AnnotatedGraph m_content{TestGraphSchema::Get()};
    bool m_isEditing = false;
};

} // namespace

TEST_CASE("Node canvas: the active node has fields, and dragging one is one step of undo")
{
    WidgetDriver driver;
    core::TypeRegistry types;
    types.Freeze();
    FieldDocument document;
    const core::NodeId node = document.m_content.m_graph.AddNode(*TestGraphSchema::Get().FindNodeType("Const.Float"));
    NodePropertySource properties(types, document.m_content);
    GraphFragment clipboard;
    NodeGraphCanvas canvas(document, properties, clipboard);
    InspectorRegistry registry;
    StandardInspectors::Register(registry);
    UndoHistory history;
    PropertyEditSession session(history);
    const InspectorContext context{.registry = registry, .session = session};
    driver.Show([&] {
        canvas.Draw({.area = {{0.0f, 0.0f}, {800.0f, 600.0f}}, .inspector = &context});
        session.EndFrame();
        return editorui::EditResult{};
    });
    canvas.Reveal(node);
    driver.Steps();

    const auto value = [&] { return std::get<float>(document.m_content.m_graph.FindNode(node)->m_properties[0]); };
    const float before = value();
    const std::size_t state = history.GetStateId();
    // The node is in the center of the canvas, and its only field is in its last row.
    driver.Drag(ImVec2(440.0f, 340.0f), ImVec2(480.0f, 340.0f));
    driver.Steps();
    CHECK(document.m_content.m_graph.FindNode(node)->m_position == glm::vec2(0.0f)); // The node did not move.
    CHECK(value() != before);
    CHECK(history.GetStateId() != state);
    REQUIRE(history.Undo());
    CHECK(value() == before);
}
