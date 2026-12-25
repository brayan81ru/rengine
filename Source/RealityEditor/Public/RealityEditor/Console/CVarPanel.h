#pragma once

#include <RealityCore/CVar/CVarValue.h>
#include <RealityEditor/Console/CVarList.h>
#include <RealityEditor/Properties/CVarPropertySource.h>
#include <RealityEditor/Properties/PropertyAddress.h>

#include <optional>
#include <string>
#include <vector>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::editorui
{
struct EditResult;
}

namespace reality::editor
{

// The docked panel of the CVars: search, categories, the layer that gives each value and reset. It reads and writes the
// values through CVarPropertySource; the layers and reset are of the CVarRegistry. Edits go to the Runtime layer, so they are seen at
// once and are not saved; reset removes that layer. A StartupOnly CVar is locked and says why.
//
// Lifetime: the CVarRegistry must outlive it. Threads: the Game Thread.
class CVarPanel
{
public:
    explicit CVarPanel(core::CVarRegistry& cvars) noexcept
        : m_cvars(cvars)
        , m_source(cvars)
    {
    }

    CVarPanel(const CVarPanel&) = delete;
    CVarPanel& operator=(const CVarPanel&) = delete;

    // The content of its window.
    void Draw();

private:
    // What is kept of each row, so that drawing does not allocate.
    struct Field
    {
        PropertyAddress address{};
        PropertyValue value{}; // A copy that the field edits, brought up to date when the CVar changes.
    };

    void DrawRow(const CVarRow& row, Field& field);
    void DrawValue(const CVarRow& row, Field& field);
    void Apply(const CVarRow& row, const Field& field, const editorui::EditResult& result);
    void ResetCategory(const std::string& category);

    core::CVarRegistry& m_cvars;
    CVarPropertySource m_source;
    CVarList m_list;
    std::vector<Field> m_fields; // Parallel to the rows of m_list.
    std::string m_query;
    // The one edit in progress, to undo it with Escape and to keep the text that is not applied yet.
    const core::ICVar* m_edited = nullptr;
    std::optional<core::CVarValue> m_previous; // Of the Runtime layer.
    std::string m_text;
    bool m_isStale = true;
};

} // namespace reality::editor
