#include <RealityCore/Reflection/MetadataValidator.h>
#include <RealityCore/Reflection/TypeBuilder.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <string_view>

using namespace reality::core;

namespace
{

struct Annotated
{
    float m_missing = 0.0f;
    float m_unknown = 0.0f;
    float m_outOfRange = 2.0f;
    float m_inverted = 0.0f;
    float m_halfSoft = 0.0f;
    bool m_wrongKind = false;
};

} // namespace

TEST_CASE("MetadataValidator: reports each mistake")
{
    TypeRegistry registry;
    TypeBuilder<Annotated>(registry, "Annotated")
        .Meta("DisplayName", "Annotated")
        .Property<&Annotated::m_missing>("Missing", {{"DisplayName", "a"}})
        .Property<&Annotated::m_unknown>("Unknown", {{"DisplayName", "a"}, {"Tooltip", "a"}, {"Minimum", 0.0}})
        .Property<&Annotated::m_outOfRange>("OutOfRange", {{"DisplayName", "a"}, {"Tooltip", "a"}, {"Max", 1.0}})
        .Property<&Annotated::m_inverted>("Inverted",
                                          {{"DisplayName", "a"}, {"Tooltip", "a"}, {"Min", 1.0}, {"Max", -1.0}})
        .Property<&Annotated::m_halfSoft>("HalfSoft", {{"DisplayName", "a"}, {"Tooltip", "a"}, {"SoftMin", 0.0}})
        .Property<&Annotated::m_wrongKind>("WrongKind", {{"DisplayName", "a"}, {"Tooltip", "a"}, {"Unit", "m"}});

    const Annotated defaults;
    const std::vector<MetadataIssue> issues = MetadataValidator::Validate(*registry.Find<Annotated>(), &defaults);
    const auto has = [&issues](std::string_view property, std::string_view key)
    {
        return std::ranges::any_of(
            issues, [&](const MetadataIssue& issue) { return issue.m_property == property && issue.m_key == key; });
    };

    CHECK(has("", "Tooltip"));
    CHECK(has("Missing", "Tooltip"));
    CHECK(has("Unknown", "Minimum"));
    CHECK(has("OutOfRange", "Max"));
    CHECK(has("Inverted", "Max"));
    CHECK(has("HalfSoft", "SoftMax"));
    CHECK(has("WrongKind", "Unit"));
}
