#pragma once

#include <RealityAssetMeta/Material/MaterialDescription.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphDiagnostic.h>
#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityEditor/Documents/IAssetDocument.h>
#include <RealityEditor/MaterialGraph/GraphShaderJob.h>
#include <RealityEditor/MaterialGraph/MaterialGraphBlackboard.h>
#include <RealityEditor/NodeGraph/GraphNodeNote.h>
#include <RealityEditor/NodeGraph/NodeGraphCanvas.h>
#include <RealityEditor/Preview/PreviewStage.h>
#include <RealityEditor/Preview/PreviewViewport.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reality::assetmeta
{
class MaterialNodeLibrary;
}

namespace reality::editor
{

class MaterialGraphDocument;
class MaterialLivePreview;
struct AssetCatalogEntry;
struct AssetDocumentContext;
struct GraphFragment;
struct InspectorContext;

// The tab of a .rmatgraph: the canvas, with the preview over its top left corner, which can be resized and hidden; and in the
// details, the values of the selected node, the parameters (MaterialGraphBlackboard), the shader base and the state of the
// material, the errors, and the code. An error that is clicked shows its node.
//
// What changes is seen at once, also in the scene and in the instances, as in MaterialEditor:
// - The default value of a parameter: engine::MaterialParameters.
// - A texture, its sampling, the blend mode, the faces: a draft with the shader that is already there.
// - The code: GraphShaderJob, once the graph has been sys.Editor.MaterialGraph.CompileDelay seconds without changes. While it
//   compiles, or if it fails, the last valid material stays.
//
// Ownership: AssetDocumentHost. Everything given must outlive it. Threads: the Game Thread.
class MaterialGraphEditor final : public IAssetDocument
{
public:
    // For the Factory of core::AssetType::Material, when the source of the entry is a .rmatgraph.
    static std::unique_ptr<IAssetDocument> Open(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                                                const assetmeta::MaterialNodeLibrary& library, GraphFragment& clipboard,
                                                GraphShaderJobDesc job, std::vector<std::string>& errors);
    ~MaterialGraphEditor() override;

    core::AssetId GetAsset() const noexcept override { return m_asset; }
    void Draw(const AssetDocumentArea& area) override;
    void DrawDetails() override;
    bool IsFocused() const noexcept override { return m_canvas.IsFocusMode(); }
    PreviewFrame GetPreviewFrame() const override;
    void OnAssetsChanged() override;
    bool HasDrafts() const noexcept override;

    std::string_view GetSettingsName() const noexcept override { return m_name; }
    bool HasUnappliedChanges() const override;
    bool ApplyChanges() override;
    void DiscardChanges() override;
    void Undo() override;
    void Redo() override;
    void EndFrame() override;

private:
    MaterialGraphEditor(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                        std::unique_ptr<MaterialGraphDocument> document, GraphFragment& clipboard, GraphShaderJobDesc job);

    void Sync(float seconds); // Asks for the shader and gives the preview what has to be drawn.
    void AcceptDrop(const glm::vec2& position); // An image of the browser, or a row of the blackboard.
    void ShowResult(); // What m_live draws now.
    std::optional<assetmeta::MaterialDescription> Describe(); // The graph with m_shader.
    bool IsCooked(); // The cooked file is what is shown.
    void DrawNodeDetails(const InspectorContext& context);
    void DrawMaterialDetails(const InspectorContext& context);
    void DrawErrors();
    void DrawCode();

    AssetDocumentContext& m_context;
    core::AssetId m_asset;
    std::string m_name;
    std::unique_ptr<MaterialGraphDocument> m_document;
    NodeGraphCanvas m_canvas; // After the document.
    MaterialGraphBlackboard m_blackboard;
    GraphShaderJob m_job;
    std::unique_ptr<MaterialLivePreview> m_live;
    PreviewStage m_stage;
    PreviewViewport m_viewport;
    std::optional<core::GeneratedMaterialShader> m_shader; // The last one that compiled.
    std::string m_shaderCode; // The MaterialShaderDesc::m_shader of the graph that m_shader was compiled from.
    std::string m_requestedCode; // Same, of the last request.
    std::vector<assetmeta::MaterialGraphDiagnostic> m_shaderDiagnostics; // Of the last run.
    std::vector<GraphNodeNote> m_notes; // Of this frame.
    std::string m_waitingCode; // Of the graph, while the delay runs.
    std::uint64_t m_request = 0; // Of the last one to m_job.
    std::uint64_t m_shaderVersion = 0; // Of m_shader.
    std::uint64_t m_shownState = 0; // UndoHistory::GetStateId of what m_live has.
    std::uint64_t m_shownVersion = 0; // m_shaderVersion of the same.
    float m_secondsUntilCompile = 0.0f;
    float m_previewWidth = 0.0f; // Zero: the default size.
    float m_previewHeight = 0.0f;
    bool m_isShown = false; // m_shownState and m_shownVersion are of m_live.
    bool m_isPreviewVisible = true;
    bool m_isWaitingForCook = false; // As in MaterialEditor.
};

} // namespace reality::editor
