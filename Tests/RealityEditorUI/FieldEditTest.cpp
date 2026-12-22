#include "WidgetDriver.h"

#include <RealityEditorUI/Widgets/CheckboxField.h>
#include <RealityEditorUI/Widgets/ColorField.h>
#include <RealityEditorUI/Widgets/ComboField.h>
#include <RealityEditorUI/Widgets/NumericField.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEditorUI/Widgets/Splitter.h>
#include <RealityEditorUI/Widgets/TextField.h>
#include <RealityEditorUI/Widgets/VectorField.h>

#include <bit>
#include <cmath>
#include <cstring>
#include <limits>

using namespace reality::editorui;

namespace
{

// Built member by member: a partial designated initializer of these descriptions does not build with -Wextra in Clang.
template <class T>
NumericFieldDesc<T> Limits(T minimum, T maximum)
{
    NumericFieldDesc<T> desc;
    desc.minimum = minimum;
    desc.maximum = maximum;
    return desc;
}

template <class T>
void TypeNumber(WidgetDriver& ui, const char* text)
{
    ui.Click(ui.Center());
    ui.Type(text);
    ui.Press(ImGuiKey_Enter);
}

bool SameBits(const void* left, const void* right, std::size_t size)
{
    return std::memcmp(left, right, size) == 0;
}

} // namespace

TEST_CASE_FIXTURE(WidgetDriver, "A drag of a number starts, changes and finishes once")
{
    float value = 1.0f;
    Show([&] { return NumericField("##v", value); });
    CHECK(caller.started == 0);

    MoveMouse(Center());
    MouseDown();
    CHECK(caller.started == 1);
    CHECK(caller.changed == 0);
    MoveMouse(ImVec2(Center().x + 100.0f, Center().y));
    CHECK(caller.changed == 1);
    CHECK(value > 1.0f);
    CHECK(caller.finished == 0);
    MouseUp();
    Steps();
    CHECK(caller.started == 1);
    CHECK(caller.finished == 1);
    CHECK(caller.cancelled == 0);
}

TEST_CASE_FIXTURE(WidgetDriver, "A click on a number types it: one edit, finished with Enter")
{
    float value = 1.0f;
    Show([&] { return NumericField("##v", value); });

    Click(Center());
    CHECK(caller.started == 1);
    CHECK(caller.finished == 0);
    Type("42.5");
    CHECK(value == 42.5f);
    Press(ImGuiKey_Enter);
    CHECK(caller.started == 1);
    CHECK(caller.changed >= 1);
    CHECK(caller.finished == 1);
    CHECK(caller.cancelled == 0);
}

TEST_CASE_FIXTURE(WidgetDriver, "Escape cancels a typed number, and a drag while it is held")
{
    float value = 1.0f;
    Show([&] { return NumericField("##v", value); });

    Click(Center());
    Type("42");
    Press(ImGuiKey_Escape);
    CHECK(caller.started == 1);
    CHECK(caller.cancelled == 1);
    CHECK(caller.finished == 0);

    MoveMouse(Center());
    MouseDown();
    MoveMouse(ImVec2(Center().x + 100.0f, Center().y));
    CHECK(caller.started == 2);
    Press(ImGuiKey_Escape);
    CHECK(caller.cancelled == 2);
    const float left = value;
    MoveMouse(ImVec2(Center().x + 200.0f, Center().y));
    MouseUp();
    Steps();
    CHECK(value == left);
    CHECK(caller.started == 2);
    CHECK(caller.finished == 0);
}

TEST_CASE_FIXTURE(WidgetDriver, "A number with a slider has the edits of both parts")
{
    float value = 0.5f;
    Show([&] { return NumericField("##v", value, {.softMinimum = 0.0f, .softMaximum = 1.0f}); });

    const ImVec2 track(min.x + 20.0f, Center().y);
    MoveMouse(track);
    MouseDown();
    CHECK(caller.started == 1);
    CHECK(value < 0.5f);
    MouseUp();
    Steps();
    CHECK(caller.finished == 1);

    MoveMouse(track);
    MouseDown();
    Press(ImGuiKey_Escape);
    MouseUp();
    CHECK(caller.cancelled == 1);

    // The number accepts what the slider does not reach.
    Click(ImVec2(max.x - 20.0f, Center().y));
    Type("7");
    Press(ImGuiKey_Enter);
    CHECK(value == 7.0f);
    CHECK(caller.finished == 2);
}

TEST_CASE_FIXTURE(WidgetDriver, "A typed number never leaves its limits, and what is not finite is not typed")
{
    float value = 5.0f;
    Show([&] { return NumericField("##v", value, Limits(0.0f, 10.0f)); });
    TypeNumber<float>(*this, "99");
    CHECK(value == 10.0f);
    TypeNumber<float>(*this, "-3");
    CHECK(value == 0.0f);
    TypeNumber<float>(*this, "nan");
    CHECK(value == 0.0f);

    value = 5.0f;
    Show([&] { return NumericField("##v", value); });
    TypeNumber<float>(*this, "inf");
    CHECK(value == 5.0f);
    TypeNumber<float>(*this, "1e999");
    CHECK(value == 5.0f);
}

TEST_CASE_FIXTURE(WidgetDriver, "A double is shown and dragged with three decimals by default")
{
    double value = 1.0;
    NumericFieldDesc<double> fine;
    fine.step = 0.0001234f;
    Show([&] { return NumericField("##v", value, fine); });
    Drag(Center(), ImVec2(Center().x + 100.0f, Center().y));
    CHECK(value > 1.0);
    CHECK(value == doctest::Approx(std::round(value * 1000.0) / 1000.0).epsilon(1.0e-12));
}

TEST_CASE_FIXTURE(WidgetDriver, "Integers of 64 bits are exact")
{
    std::int64_t value = 0;
    Show([&] { return NumericField("##v", value); });
    TypeNumber<std::int64_t>(*this, "9007199254740993"); // 2^53 + 1
    CHECK(value == 9007199254740993ll);
    TypeNumber<std::int64_t>(*this, "-9223372036854775807");
    CHECK(value == -9223372036854775807ll);

    value = 9007199254740993ll;
    Steps();
    Drag(Center(), ImVec2(Center().x + 100.0f, Center().y));
    CHECK(value > 9007199254740993ll);
    CHECK(value < 9007199254740993ll + 200);
    CHECK((value - 9007199254740993ll) > 0);

    std::uint64_t large = 0;
    Show([&] { return NumericField("##u", large); });
    TypeNumber<std::uint64_t>(*this, "18446744073709551615");
    CHECK(large == std::numeric_limits<std::uint64_t>::max());
    // A drag at the limit does not wrap around.
    Drag(Center(), ImVec2(Center().x + 100.0f, Center().y));
    CHECK(large == std::numeric_limits<std::uint64_t>::max());
    large = 18446744073709551000ull;
    Steps();
    Drag(Center(), ImVec2(Center().x - 100.0f, Center().y));
    CHECK(large < 18446744073709551000ull);
    CHECK(large > 18446744073709550000ull);

    std::int8_t small = 0;
    Show([&] { return NumericField("##s", small); });
    TypeNumber<std::int8_t>(*this, "1000");
    CHECK(small == 127);
}

TEST_CASE_FIXTURE(WidgetDriver, "A typed integer that does not fit is saturated, not wrapped around")
{
    std::int32_t integer = 5;
    Show([&] { return NumericField("##i", integer); });
    TypeNumber<std::int32_t>(*this, "3000000000");
    CHECK(integer == std::numeric_limits<std::int32_t>::max());
    TypeNumber<std::int32_t>(*this, "-99999999999999999999");
    CHECK(integer == std::numeric_limits<std::int32_t>::min());

    std::uint32_t natural = 5;
    Show([&] { return NumericField("##u", natural); });
    TypeNumber<std::uint32_t>(*this, "-1");
    CHECK(natural == 0u);
    TypeNumber<std::uint32_t>(*this, "5000000000");
    CHECK(natural == std::numeric_limits<std::uint32_t>::max());

    std::int32_t hexadecimal = 0;
    NumericFieldDesc<std::int32_t> hex;
    hex.format = "%X";
    Show([&] { return NumericField("##x", hexadecimal, hex); });
    TypeNumber<std::int32_t>(*this, "1F");
    CHECK(hexadecimal == 31);
}

TEST_CASE_FIXTURE(WidgetDriver, "The value of the active object may be typed to give it to all the selected ones")
{
    float value = 5.0f;
    Show([&] { return NumericField("##v", value, {}, true); });
    Click(Center());
    CHECK(caller.changed == 0);
    Type("5");
    CHECK(caller.changed >= 1);
    CHECK(value == 5.0f);

    Press(ImGuiKey_Enter);
    std::int32_t integer = 7;
    Show([&] { return NumericField("##i", integer, {}, true); });
    const int before = caller.changed;
    Click(Center());
    CHECK(caller.changed == before);
    Type("7");
    CHECK(caller.changed == before + 1);
    CHECK(integer == 7);
}

TEST_CASE_FIXTURE(WidgetDriver, "Tab goes from one axis to the next, finishing and starting in one frame")
{
    glm::vec3 value(1.0f, 2.0f, 3.0f);
    Show([&] { return VectorField("##v", value); });
    const float component = (max.x - min.x) / 3.0f;
    Click(ImVec2(min.x + component * 0.5f, Center().y));
    CHECK(caller.started == 1);
    Type("10");
    Press(ImGuiKey_Tab);
    CHECK(caller.finished == 1);
    CHECK(caller.started == 2);
    CHECK(caller.startedAndFinishedInOneFrame == 1);
    CHECK(caller.isOpen);
    Type("20");
    Press(ImGuiKey_Tab);
    Type("30");
    CHECK(caller.finished == 2);
    CHECK(caller.started == 3);
    Chord(ImGuiMod_Shift, ImGuiKey_Tab);
    CHECK(caller.finished == 3);
    CHECK(caller.started == 4);
    Press(ImGuiKey_Enter);
    CHECK(caller.finished == 4);
    CHECK(caller.cancelled == 0);
    CHECK(value == glm::vec3(10.0f, 20.0f, 30.0f));
    CHECK(caller.components == 7);
}

TEST_CASE_FIXTURE(WidgetDriver, "A drag of one axis only changes that component, and Escape cancels it")
{
    glm::dvec3 value(1.0, 2.0, 3.0);
    Show([&] { return VectorField("##v", value); });
    const float component = (max.x - min.x) / 3.0f;
    const ImVec2 second(min.x + component * 1.5f, Center().y);
    Drag(second, ImVec2(second.x + 80.0f, second.y));
    CHECK(caller.started == 1);
    CHECK(caller.finished == 1);
    CHECK(caller.components == 2);
    CHECK(value.x == 1.0);
    CHECK(value.y > 2.0);
    CHECK(value.z == 3.0);

    Click(second);
    Type("9");
    Press(ImGuiKey_Escape);
    CHECK(caller.started == 2);
    CHECK(caller.cancelled == 1);
    CHECK_FALSE(caller.isOpen);
}

TEST_CASE_FIXTURE(WidgetDriver, "A checkbox is a whole edit, and from mixed it gives true")
{
    bool value = false;
    bool isMixed = false;
    Show([&] { return CheckboxField("##v", value, isMixed); });
    Click(Center());
    CHECK(value);
    CHECK(caller.started == 1);
    CHECK(caller.changed == 1);
    CHECK(caller.finished == 1);
    CHECK(caller.startedAndFinishedInOneFrame == 1);

    isMixed = true;
    Click(Center());
    CHECK(value);
    CHECK(caller.changed == 2);
}

TEST_CASE_FIXTURE(WidgetDriver, "Choosing in a list is a whole edit, and the current choice is none")
{
    constexpr const char* items[] = {"Same", "Same", "Other"};
    std::optional<std::size_t> selected = 17; // Unknown: kept until the user chooses.
    Show([&] { return ComboField("##v", selected, items); });
    CHECK(selected == 17u);

    const auto choose = [this](int index) {
        Click(Center());
        const ImGuiWindow* const list = FindPopup("##Combo");
        REQUIRE(list != nullptr);
        const ImGuiStyle& style = ImGui::GetStyle();
        const float row = ImGui::GetTextLineHeight() + style.ItemSpacing.y;
        Click(ImVec2(list->Pos.x + 40.0f,
                     list->Pos.y + style.WindowPadding.y + row * static_cast<float>(index) + row * 0.4f));
    };
    Frame([] {}); // The style is read outside of a window.
    Show(field);
    choose(1);
    CHECK(selected == 1u);
    CHECK(caller.started == 1);
    CHECK(caller.finished == 1);
    CHECK(caller.changed == 1);
    choose(1);
    CHECK(caller.changed == 1);
    CHECK(caller.started == 1);
}

TEST_CASE_FIXTURE(WidgetDriver, "A color is edited from its first change until the picker closes")
{
    glm::vec4 value(0.2f, 0.4f, 0.6f, 0.8f);
    Show([&] { return ColorField("##v", value); });
    const ImVec2 swatch(min.x + 8.0f, Center().y);

    const auto openAndPick = [this, swatch] {
        Click(swatch);
        const ImGuiWindow* const picker = FindPopup("##Popup");
        REQUIRE(picker != nullptr);
        const ImVec2 square(picker->Pos.x + 40.0f, picker->Pos.y + 40.0f);
        MoveMouse(square);
        MouseDown();
        MoveMouse(ImVec2(square.x + 30.0f, square.y + 10.0f));
        MouseUp();
    };

    Click(swatch);
    CHECK(caller.started == 0); // Open, but nothing changed yet.
    Click(Outside());
    CHECK(caller.started == 0);
    CHECK(caller.finished == 0);

    openAndPick();
    CHECK(caller.started == 1);
    CHECK(caller.changed >= 1);
    CHECK(caller.finished == 0);
    CHECK(caller.components == 15);
    Click(Outside());
    CHECK(caller.finished == 1);
    CHECK(value.w == 0.8f);

    openAndPick();
    CHECK(caller.started == 2);
    Press(ImGuiKey_Escape);
    CHECK(caller.cancelled == 1);
    CHECK(caller.finished == 1);
    CHECK(FindPopup("##Popup") == nullptr);
}

TEST_CASE_FIXTURE(WidgetDriver, "A text is edited from the focus until it leaves")
{
    std::string value = "abc";
    Show([&] { return TextField("##v", value); });

    Click(Center());
    CHECK(caller.started == 1);
    Press(ImGuiKey_End);
    Type("de");
    CHECK(value == "abcde");
    CHECK(caller.changed >= 1);
    Press(ImGuiKey_Enter);
    CHECK(caller.finished == 1);

    Click(Center());
    Press(ImGuiKey_End);
    Type("f");
    Click(Outside());
    CHECK(caller.started == 2);
    CHECK(caller.finished == 2);
    CHECK(value == "abcdef");

    Click(Center());
    Press(ImGuiKey_End);
    Type("g");
    Press(ImGuiKey_Escape);
    CHECK(caller.started == 3);
    CHECK(caller.cancelled == 1);
    CHECK(caller.finished == 2);
}

TEST_CASE_FIXTURE(WidgetDriver, "The value that the caller sets after an edit stays")
{
    std::string value = "abc";
    Show([&] {
        const EditResult result = TextField("##v", value);
        if (result.finished)
        {
            value = "normalized";
        }
        return result;
    });
    Click(Center());
    Press(ImGuiKey_End);
    Type(" ");
    Press(ImGuiKey_Enter);
    Steps();
    CHECK(value == "normalized");
    CHECK(caller.started == 1);
}

TEST_CASE_FIXTURE(WidgetDriver, "A text of several lines is finished with Ctrl+Enter")
{
    std::string value = "one";
    Show([&] { return TextAreaField("##v", value, 3); });

    Click(ImVec2(min.x + 100.0f, min.y + 8.0f));
    Press(ImGuiKey_End);
    Press(ImGuiKey_Enter);
    Type("two");
    CHECK(value == "one\ntwo");
    CHECK(caller.finished == 0);
    Chord(ImGuiMod_Ctrl, ImGuiKey_Enter);
    CHECK(caller.started == 1);
    CHECK(caller.finished == 1);

    Click(ImVec2(min.x + 100.0f, min.y + 8.0f));
    Type("x");
    Press(ImGuiKey_Escape);
    CHECK(caller.cancelled == 1);
}

TEST_CASE_FIXTURE(WidgetDriver, "A text of 100 KB is never cut")
{
    const std::string original(100 * 1024, 'a');
    std::string value = original;
    Show([&] { return TextField("##v", value); });
    Steps();
    CHECK(value == original);
    Click(Center());
    Press(ImGuiKey_End);
    Type("z");
    Press(ImGuiKey_Enter);
    CHECK(value.size() == original.size() + 1);
    CHECK(value == original + "z");

    value = original;
    Show([&] { return TextAreaField("##area", value); });
    Click(ImVec2(min.x + 100.0f, min.y + 8.0f));
    Press(ImGuiKey_End);
    Type("z");
    Chord(ImGuiMod_Ctrl, ImGuiKey_Enter);
    CHECK(value.size() == original.size() + 1);

    std::string query = original;
    Show([&] {
        SearchField("##search", query);
        return EditResult{};
    });
    Click(ImVec2(min.x + 100.0f, Center().y));
    Press(ImGuiKey_End);
    Type("z");
    CHECK(query.size() == original.size() + 1);
}

TEST_CASE_FIXTURE(WidgetDriver, "A search is cleared with Escape and with its button")
{
    std::string query;
    int changes = 0;
    Show([&] {
        changes += SearchField("##v", query);
        return EditResult{};
    });
    Click(Center());
    Type("mesh");
    CHECK(query == "mesh");
    Press(ImGuiKey_Escape);
    CHECK(query.empty());

    Click(Center());
    Type("lamp");
    const int before = changes;
    const float side = ImGui::GetCurrentContext()->FontSizeBase;
    Click(ImVec2(max.x - side * 0.8f, Center().y)); // With the focus still in the field.
    Steps();
    CHECK(query.empty());
    CHECK(changes == before + 1);

    CHECK(MatchesSearch("StaticMesh", "mesh"));
    CHECK(MatchesSearch("anything", ""));
    CHECK_FALSE(MatchesSearch("Mesh", "meshes"));
    CHECK_FALSE(MatchesSearch("", "a"));
}

TEST_CASE_FIXTURE(WidgetDriver, "A splitter follows the mouse inside its limits, and reports the drag as one edit")
{
    float size = 100.0f;
    Show([&] {
        return Splitter("##s", SplitterAxis::Vertical, SplitterSide::Before, size, 50.0f, 200.0f, 100.0f);
    });
    const ImVec2 start = Center();
    MoveMouse(start);
    MouseDown();
    CHECK(caller.started == 1);
    MoveMouse(ImVec2(start.x + 500.0f, start.y));
    CHECK(size == 200.0f);
    MoveMouse(ImVec2(start.x + 20.0f, start.y));
    CHECK(size == 120.0f);
    MouseUp();
    Steps();
    CHECK(caller.finished == 1);

    float after = 100.0f;
    Show([&] {
        return Splitter("##a", SplitterAxis::Horizontal, SplitterSide::After, after, 50.0f, 200.0f, 100.0f);
    });
    Drag(Center(), ImVec2(Center().x, Center().y + 30.0f));
    CHECK(after == 70.0f);
}

TEST_CASE_FIXTURE(WidgetDriver, "Drawing a field without touching it does not change a bit, nor reports anything")
{
    struct Values
    {
        bool boolean = true;
        float nan = std::bit_cast<float>(0x7fc01234u);
        float negativeZero = -0.0f;
        float denormal = std::numeric_limits<float>::denorm_min();
        float precise = 0.123456789f;
        float outside = 500.0f;
        float slider = -7.0f;
        double large = 1.0e300;
        std::int64_t integer = std::numeric_limits<std::int64_t>::min();
        glm::vec3 vector{std::numeric_limits<float>::infinity(), 1.0e-9f, -1.0e9f};
        glm::vec3 color{0.1234567f, 7.5f, -1.0f};
        glm::vec4 alpha{0.3333333f, 0.5f, 0.7f, 2.0f};
        std::optional<std::size_t> choice = 5;
        std::string text = "line\r\n\ttab";
        float size = 1000.0f;
    };
    Values values;
    std::string query = "Query";
    const Values original;
    constexpr const char* items[] = {"a"};
    int events = 0;
    const auto add = [&events](const EditResult& result) {
        events += result.started || result.changed || result.finished || result.cancelled;
    };
    Show([&] {
        add(CheckboxField("##b", values.boolean));
        add(NumericField("##nan", values.nan));
        add(NumericField("##zero", values.negativeZero));
        add(NumericField("##denormal", values.denormal));
        add(NumericField("##precise", values.precise));
        add(NumericField("##outside", values.outside, Limits(0.0f, 1.0f)));
        add(NumericField("##slider", values.slider, {.softMinimum = 0.0f, .softMaximum = 1.0f}));
        add(NumericField("##large", values.large));
        add(NumericField("##integer", values.integer));
        add(VectorField("##vector", values.vector));
        add(ColorField("##color", values.color));
        add(ColorField("##alpha", values.alpha));
        add(ComboField("##choice", values.choice, items));
        add(TextField("##text", values.text));
        add(TextAreaField("##area", values.text));
        CHECK_FALSE(SearchField("##search", query));
        add(Splitter("##split", SplitterAxis::Horizontal, SplitterSide::Before, values.size, 0.0f, 10.0f));
        return EditResult{};
    });
    // The mouse passes over all of them.
    for (float y = 0.0f; y < 700.0f; y += 6.0f)
    {
        MoveMouse(ImVec2(100.0f, y));
    }
    Click(Outside());

    CHECK(events == 0);
    CHECK(values.boolean == original.boolean);
    CHECK(SameBits(&values.nan, &original.nan, sizeof(float)));
    CHECK(SameBits(&values.negativeZero, &original.negativeZero, sizeof(float)));
    CHECK(SameBits(&values.denormal, &original.denormal, sizeof(float)));
    CHECK(SameBits(&values.precise, &original.precise, sizeof(float)));
    CHECK(SameBits(&values.outside, &original.outside, sizeof(float)));
    CHECK(SameBits(&values.slider, &original.slider, sizeof(float)));
    CHECK(SameBits(&values.large, &original.large, sizeof(double)));
    CHECK(values.integer == original.integer);
    CHECK(SameBits(&values.vector, &original.vector, sizeof(glm::vec3)));
    CHECK(SameBits(&values.color, &original.color, sizeof(glm::vec3)));
    CHECK(SameBits(&values.alpha, &original.alpha, sizeof(glm::vec4)));
    CHECK(values.choice == original.choice);
    CHECK(values.text == original.text);
    CHECK(values.size == original.size);
}

TEST_CASE_FIXTURE(WidgetDriver, "A number only typed into and left does not lose precision")
{
    float value = 0.123456789f;
    const float original = value;
    Show([&] { return NumericField("##v", value); });
    Click(Center());
    Click(Outside());
    CHECK(SameBits(&value, &original, sizeof(float)));
    CHECK(caller.started == 1);
    CHECK(caller.finished == 1);
    CHECK(caller.changed == 0);
}
