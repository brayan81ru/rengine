#include <RealityCore/Reflection/EnumBuilder.h>
#include <RealityCore/Reflection/TypeBuilder.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>

#include "MemoryLogSink.h"
#include "ScopedLogSink.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace reality::core;

namespace
{

// The same types as two builds of the program would declare them.
namespace v1
{

struct Bulb
{
    float m_watts = 0.0f;
};

struct Lamp
{
    std::string m_name;
    float m_watts = 0.0f;
    std::int32_t m_removed = 0;
    std::int32_t m_retyped = 0;
    std::vector<Bulb> m_bulbs;
};

void Register(TypeRegistry& registry)
{
    TypeBuilder<Bulb>(registry, "Bulb").Property<&Bulb::m_watts>("Watts");
    TypeBuilder<Lamp>(registry, "Lamp")
        .Property<&Lamp::m_name>("Name")
        .Property<&Lamp::m_watts>("Watts")
        .Property<&Lamp::m_removed>("Removed")
        .Property<&Lamp::m_retyped>("Retyped")
        .Property<&Lamp::m_bulbs>("Bulbs");
    registry.Freeze();
}

} // namespace v1

namespace v2
{

std::vector<std::string> g_upgrades;

struct Bulb
{
    float m_oldWatts = 0.0f;
    float m_lumens = -1.0f;
};

struct Lamp
{
    std::string m_name;
    float m_oldWatts = 0.0f;
    float m_lumens = -1.0f;
    float m_retyped = 3.0f;
    std::uint32_t m_added = 11;
    std::vector<Bulb> m_bulbs;
};

void UpgradeBulb(Bulb& bulb, std::uint32_t storedVersion)
{
    g_upgrades.push_back("Bulb " + std::to_string(storedVersion));
    bulb.m_lumens = bulb.m_oldWatts * 10.0f;
}

void UpgradeLamp(Lamp& lamp, std::uint32_t storedVersion)
{
    g_upgrades.push_back("Lamp " + std::to_string(storedVersion));
    lamp.m_lumens = lamp.m_oldWatts * 10.0f;
    for (const Bulb& bulb : lamp.m_bulbs)
    {
        lamp.m_lumens += bulb.m_lumens; // Already converted.
    }
}

void Register(TypeRegistry& registry)
{
    TypeBuilder<Bulb>(registry, "Bulb", 2)
        .DeprecatedProperty<&Bulb::m_oldWatts>("Watts")
        .Property<&Bulb::m_lumens>("Lumens")
        .Upgrade<&UpgradeBulb>();
    TypeBuilder<Lamp>(registry, "Lamp", 2)
        .Property<&Lamp::m_name>("Name")
        .DeprecatedProperty<&Lamp::m_oldWatts>("Watts")
        .Property<&Lamp::m_lumens>("Lumens")
        .Property<&Lamp::m_retyped>("Retyped")
        .Property<&Lamp::m_added>("Added")
        .Property<&Lamp::m_bulbs>("Bulbs")
        .Upgrade<&UpgradeLamp>();
    registry.Freeze();
}

} // namespace v2

} // namespace

TEST_CASE("ArchiveSerializer: loads an archive of an older version")
{
    TypeRegistry oldRegistry;
    v1::Register(oldRegistry);
    TypeRegistry newRegistry;
    v2::Register(newRegistry);

    const auto archive =
        ArchiveSerializer(oldRegistry).Write(v1::Lamp{"desk", 6.0f, 99, 5, {v1::Bulb{1.0f}, v1::Bulb{2.0f}}});
    REQUIRE(archive.has_value());

    v2::g_upgrades.clear();
    const ArchiveSerializer serializer(newRegistry);
    v2::Lamp lamp;
    REQUIRE(serializer.Read(*archive, lamp) == ArchiveReadResult::Success);
    CHECK(lamp.m_name == "desk");
    CHECK(lamp.m_oldWatts == 6.0f);
    CHECK(lamp.m_lumens == 90.0f);
    CHECK(lamp.m_retyped == 3.0f); // Its type changed: skipped.
    CHECK(lamp.m_added == 11);     // Missing in the file: kept.
    CHECK(v2::g_upgrades == std::vector<std::string>{"Bulb 1", "Bulb 1", "Lamp 1"});

    // Deprecated properties are not written back, and the current version is not upgraded.
    const auto rewritten = serializer.Write(lamp);
    REQUIRE(rewritten.has_value());
    v2::g_upgrades.clear();
    v2::Lamp again;
    REQUIRE(serializer.Read(*rewritten, again) == ArchiveReadResult::Success);
    CHECK(again.m_oldWatts == 0.0f);
    CHECK(again.m_lumens == 90.0f);
    CHECK(v2::g_upgrades.empty());

    v1::Lamp older;
    CHECK(ArchiveSerializer(oldRegistry).Read(*rewritten, older) == ArchiveReadResult::NewerType);
}

namespace
{

enum class Narrow : std::uint8_t
{
    A = 1,
};

enum class Wide : std::uint16_t
{
    A = 1,
};

struct OldPalette
{
    std::vector<Narrow> m_colors;
    std::int32_t m_after = 0;
};

struct NewPalette
{
    std::vector<Wide> m_colors{Wide::A};
    std::int32_t m_after = 0;
};

} // namespace

TEST_CASE("ArchiveSerializer: an enum whose underlying type changed is skipped, not reinterpreted")
{
    TypeRegistry oldRegistry;
    EnumBuilder<Narrow>(oldRegistry, "Color").Value("A", Narrow::A);
    TypeBuilder<OldPalette>(oldRegistry, "Palette")
        .Property<&OldPalette::m_colors>("Colors")
        .Property<&OldPalette::m_after>("After");
    oldRegistry.Freeze();
    TypeRegistry newRegistry;
    EnumBuilder<Wide>(newRegistry, "Color").Value("A", Wide::A);
    TypeBuilder<NewPalette>(newRegistry, "Palette")
        .Property<&NewPalette::m_colors>("Colors")
        .Property<&NewPalette::m_after>("After");
    newRegistry.Freeze();

    const auto archive = ArchiveSerializer(oldRegistry).Write(OldPalette{{Narrow::A, Narrow::A}, 8});
    REQUIRE(archive.has_value());

    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scopedSink(sink);
    const ArchiveSerializer serializer(newRegistry);

    NewPalette palette;
    CHECK(serializer.Read(*archive, palette) == ArchiveReadResult::Success);
    CHECK(palette.m_colors == std::vector<Wide>{Wide::A});
    CHECK(palette.m_after == 8);
    REQUIRE(sink->m_entries.size() == 1u);
    CHECK(sink->m_entries[0].m_level == LogLevel::Warning);
    CHECK(sink->m_entries[0].m_message.find("Palette.Colors") != std::string::npos);

    // Once per read, not once per process.
    CHECK(serializer.Read(*archive, palette) == ArchiveReadResult::Success);
    CHECK(sink->m_entries.size() == 2u);
}

namespace
{

struct OldDot
{
    std::int32_t m_size = 0;
    std::int32_t m_gone = 0;
};

struct OldDots
{
    std::vector<OldDot> m_dots;
};

struct NewDot
{
    float m_size = 1.0f;
};

struct NewDots
{
    std::vector<NewDot> m_dots;
};

} // namespace

TEST_CASE("ArchiveSerializer: a property that changed type is reported once for all the elements")
{
    TypeRegistry oldRegistry;
    TypeBuilder<OldDot>(oldRegistry, "Dot").Property<&OldDot::m_size>("Size").Property<&OldDot::m_gone>("Gone");
    TypeBuilder<OldDots>(oldRegistry, "Dots").Property<&OldDots::m_dots>("Dots");
    oldRegistry.Freeze();
    TypeRegistry newRegistry;
    TypeBuilder<NewDot>(newRegistry, "Dot").Property<&NewDot::m_size>("Size");
    TypeBuilder<NewDots>(newRegistry, "Dots").Property<&NewDots::m_dots>("Dots");
    newRegistry.Freeze();

    const auto archive = ArchiveSerializer(oldRegistry).Write(OldDots{{OldDot{}, OldDot{}, OldDot{}}});
    REQUIRE(archive.has_value());

    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scopedSink(sink);

    NewDots dots;
    CHECK(ArchiveSerializer(newRegistry).Read(*archive, dots) == ArchiveReadResult::Success);
    CHECK(dots.m_dots.size() == 3u);
    // Nothing about "Gone", which does not exist anymore.
    REQUIRE(sink->m_entries.size() == 1u);
    CHECK(sink->m_entries[0].m_message.find("Dot.Size") != std::string::npos);
}
