#pragma once

#include <cstdint>

namespace reality::core
{

// Origins of a value, from the lowest to the highest precedence. A CVar keeps one optional value
// per layer and the highest one present is effective. Clearing a layer reveals the one below, so
// changing the scalability profile neither loses nor overrides what the user chose.
enum class CVarLayer : std::uint8_t
{
    Default, // Given in the definition. Cannot be set or cleared.
    Project, // ProjectSettings/Engine.ini of the project
    Scalability, // Active profile of Config/Scalability.ini
    User, // Settings chosen by the user; the only layer the engine saves.
    CommandLine,
    Runtime, // Console, scripts and code. Never saved.
};

} // namespace reality::core
