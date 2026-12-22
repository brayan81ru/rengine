#pragma once

#include <cstdint>

namespace reality::engine
{

// What may change of an object while the game runs, as in Unreal, so that later systems can cache what depends on
// it. From less to more mobile: the order matters. Stored in files: do not change the numbers.
//
// A child is at least as mobile as its parent. Source, with the extension to Stationary:
// https://dev.epicgames.com/documentation/en-us/unreal-engine/actor-mobility-in-unreal-engine
enum class Mobility : std::uint8_t
{
    Static = 0, // Nothing: neither its transform nor, in lights, its light.
    Stationary = 1, // It does not move, but the rest may change, such as the intensity of a light.
    Movable = 2,
};

} // namespace reality::engine
