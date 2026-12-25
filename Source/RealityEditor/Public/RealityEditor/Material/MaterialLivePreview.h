#pragma once

#include <RealityAssetMeta/Material/MaterialDescription.h>
#include <RealityCore/Formats/AssetId.h>

#include <RealityCore/Material/GeneratedMaterialShader.h>

#include <optional>

namespace reality::engine
{
class SceneExtractor;
}

namespace reality::editor
{

// Makes the engine draw a material as it is being edited, before it is saved: in the preview, and also in the scene, in all
// the objects that use it and in its instances.
//
// - If only values of parameters change, such as in a drag, engine::MaterialParameters: it only copies the block to the GPU.
// - Otherwise (textures, sampling, blend mode, faces, options, parent), a draft: the .rmat that the cooker would write, in
//   memory, in the place of the cooked one (SceneExtractor::SetMaterialDraft). The loader, the renderer and the shaders are
//   those of the game.
//
// A texture that had never been cooked for that use is missing until the material is saved and cooked. An option that no
// material had asks for its pipelines in the background, and is grey meanwhile.
//
// Ownership: MaterialEditor. The extractor must outlive it. Threads: the Game Thread, outside of an extraction.
class MaterialLivePreview
{
public:
    MaterialLivePreview(engine::SceneExtractor& extractor, core::AssetId material) noexcept;
    ~MaterialLivePreview(); // Stop.

    MaterialLivePreview(const MaterialLivePreview&) = delete;
    MaterialLivePreview& operator=(const MaterialLivePreview&) = delete;

    // The same again costs nothing.
    // shader: of the master of a material graph, whose program goes inside the draft.
    void Show(const assetmeta::MaterialDescription& material, const core::GeneratedMaterialShader* shader = nullptr);

    // Puts into a draft what was only given as values of parameters. Before the files of the material change, so that
    // Stop goes from what is shown to the cooked file without showing older values in between.
    void Commit();

    // Back to the cooked file: the material was discarded, or it has been cooked with what was shown.
    void Stop();

private:
    engine::SceneExtractor& m_extractor;
    core::AssetId m_material;
    std::optional<assetmeta::MaterialDescription> m_shown;
    std::optional<core::GeneratedMaterialShader> m_shader; // Of m_shown.
};

} // namespace reality::editor
