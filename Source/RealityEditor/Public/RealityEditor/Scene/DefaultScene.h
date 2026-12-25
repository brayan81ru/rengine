#pragma once

namespace reality::engine
{
class World;
}

namespace reality::editor
{

// What a new scene has: a camera, the Sun and a sky, so that it is never black.
//
// CVars, read when used: sys.Editor.DefaultScene.Floor and .Object, logical paths of two meshes, such as
// "Props/Ground.rmesh", and .Sky, of a sky texture. Empty, the default, leaves them out (without .Sky, the sky has a
// single color); the .ini of the project gives them. sys.Editor.DefaultScene.SkyIntensity: cd/m2, defaults to 9000.
//
// Threads: the Game Thread.
class DefaultScene
{
public:
    DefaultScene() = delete;

    // world: empty.
    static void Populate(engine::World& world);
};

} // namespace reality::editor
