#pragma once

#include <RealityCore/Math/Glm.h>

#include <string_view>

namespace reality::renderer
{
struct CameraProxy;
}

namespace reality::engine
{

// Text at a point of the world, for debugging: the name of an entity, a value. Always in front of the scene, with the
// size of the font of Dear ImGui, and behind its windows. For text of the game, see renderer::TextLayout.
//
// Stateless. Threads: the Game Thread, between ImGuiSession::BeginFrame and EndFrame.
class DebugText
{
public:
    DebugText() = delete;

    // camera: the one of the proxy of this frame, after SceneExtractor::Extract, so that the text does not lag behind.
    // position: world space; the text is centered on it. Nothing is drawn if it is behind the camera.
    // text: UTF-8, may have several lines. color: linear, not premultiplied, as in core::DebugStyle.
    static void Draw(const renderer::CameraProxy& camera, const glm::dvec3& position, std::string_view text,
                     const glm::vec4& color = glm::vec4(1.0f));
};

} // namespace reality::engine
