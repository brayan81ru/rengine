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
// "Props/Ground.rmesh", which the .ini of the project gives; empty, the default, leaves them out.
// sys.Editor.DefaultScene.Sky, of a sky texture: by default that of the engine, "Engine/Sky/DefaultSky.dds"; empty, a sky
// of a single color. sys.Editor.DefaultScene.SkyIntensity: cd/m2, defaults to 9000.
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
