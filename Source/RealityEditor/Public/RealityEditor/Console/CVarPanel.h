#pragma once

#include <RealityCore/CVar/CVarValue.h>
#include <RealityEditor/Console/CVarList.h>

#include <optional>
#include <string>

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
// CVarRegistry directly (Ticket E.9 moves it to the property model). Edits go to the Runtime layer, so they are seen at
// once and are not saved; reset removes that layer. A StartupOnly CVar is locked and says why.
//
// Lifetime: the CVarRegistry must outlive it. Threads: the Game Thread.
class CVarPanel
{
public:
    explicit CVarPanel(core::CVarRegistry& cvars) noexcept
        : m_cvars(cvars)
    {
    }

    CVarPanel(const CVarPanel&) = delete;
    CVarPanel& operator=(const CVarPanel&) = delete;

    // The content of its window.
    void Draw();

private:
    void DrawRow(const CVarRow& row);
    void DrawValue(const CVarRow& row);
    void Apply(const CVarRow& row, const editorui::EditResult& result, const core::CVarValue& value);
    void ResetCategory(const std::string& category);

    core::CVarRegistry& m_cvars;
    CVarList m_list;
    std::string m_query;
    // The one edit in progress, to undo it with Escape and to keep the text that is not applied yet.
    const core::ICVar* m_edited = nullptr;
    std::optional<core::CVarValue> m_previous; // Of the Runtime layer.
    std::string m_text;
    bool m_isStale = true;
};

} // namespace reality::editor
