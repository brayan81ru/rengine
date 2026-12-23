#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityEngine/Transform/Tag.h>

namespace reality::engine
{
class World;
}

namespace reality::sandbox
{

// What is needed to judge the shadows of the point and spot lights, behind the initial camera. To be seen at night. From the
// left to the right of who turns around, and then to the back:
// - a room with walls of 10 cm and a bulb inside of a cage, whose bars cross all the edges of its cube of maps;
// - a table with a lamp of a shade, whose bulb is a few centimeters from it;
// - a bulb that swings over some crates, moved by SandboxMotion;
// - three equal posts, lit by sources of 1, 5 and 20 cm;
// - a corridor with 48 still lamps.
class NightSceneBuilder
{
public:
    // The bulb that swings, and the point where it hangs from.
    static constexpr engine::Tag kSwingingBulb = engine::Tag::FromName("SandboxSwingingBulb");
    static constexpr glm::dvec3 kSwingPivot{0.0, 3.6, 14.5};

    NightSceneBuilder() = delete;

    static void Build(engine::World& world);
};

} // namespace reality::sandbox
