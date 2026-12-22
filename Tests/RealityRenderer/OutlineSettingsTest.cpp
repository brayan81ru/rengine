#include "Outline/OutlineSettings.h"

#include "../RealityRHI/Gpu/ScopedCVar.h"

#include <RealityCore/Math/ColorText.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>

using namespace reality::renderer;
using reality::core::ColorText;

TEST_CASE("OutlineSettings: the jump flood reaches the thickness and its antialiasing")
{
    const auto count = [](float thickness) {
        OutlineSettings settings;
        settings.thickness = thickness;
        return settings.GetJumpPassCount();
    };
    CHECK(count(0.0f) == 0);
    CHECK(count(0.5f) == 3);
    CHECK(count(2.0f) == 3);
    CHECK(count(3.0f) == 4);
    CHECK(count(6.0f) == 4);
    CHECK(count(6.5f) == 5);
    CHECK(count(OutlineSettings::kMaxThickness) == 8);
}

TEST_CASE("OutlineSettings: CVars are limited, and a color that is not valid is the default one")
{
    const OutlineSettings defaults = OutlineSettings::FromCVars();
    CHECK(defaults.thickness == 3.0f);
    CHECK(defaults.color == *ColorText::Parse("#FFA000FF"));
    CHECK(defaults.occludedColor == *ColorText::Parse("#FFA00060"));

    ScopedCVar thickness("r.Outline.Thickness", 100.0f);
    const ScopedCVar color("r.Outline.Color", std::string("#00FF0080"));
    const ScopedCVar occluded("r.Outline.OccludedColor", std::string("orange"));
    OutlineSettings settings = OutlineSettings::FromCVars();
    CHECK(settings.thickness == OutlineSettings::kMaxThickness);
    CHECK(settings.color == *ColorText::Parse("#00FF0080"));
    CHECK(settings.occludedColor == defaults.occludedColor);
    thickness.Set(-1.0f);
    settings = OutlineSettings::FromCVars();
    CHECK(settings.thickness == 0.0f);
    CHECK(settings.GetJumpPassCount() == 0);
}
