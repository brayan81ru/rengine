#pragma once

#include <RealityAssetMeta/CookPlatform.h>
#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Commands/UndoHistory.h>
#include <RealityEditor/Deploy/CookPolicyDraft.h>
#include <RealityEditor/Deploy/CookPolicyPropertySource.h>
#include <RealityEditor/Project/SettingsTextFile.h>

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reality::editor
{

// Assets.rcook while it is edited: the deployment profiles and the settings by type of asset. Like AssetMetaDocument, nothing
// is written nor cooked until Apply, and it has its own undo. Whoever calls Apply cooks again.
//
// A profile is known by its name, also in the .rmeta of the assets, which this never changes: ProfileUsageScan counts them
// before it is renamed or removed.
//
// Ownership: DeployPanel. types must outlive it. Threads: the Game Thread.
class CookPolicyDocument
{
public:
    // types: with AssetMetaTypes, frozen. file: ProjectLayout::GetCookPolicyFile; without it, a policy without profiles.
    // nullptr, with the reasons in errors, if it cannot be read: it is never replaced by a default one.
    static std::unique_ptr<CookPolicyDocument> Open(const core::TypeRegistry& types, std::filesystem::path file,
                                                    std::vector<std::string>& errors);

    CookPolicyDocument(const CookPolicyDocument&) = delete;
    CookPolicyDocument& operator=(const CookPolicyDocument&) = delete;

    const assetmeta::CookPolicy& GetPolicy() const noexcept { return m_draft.m_policy; }
    CookPolicyPropertySource& GetSource() noexcept { return m_source; }
    PropertyEditSession& GetSession() noexcept { return m_session; }
    UndoHistory& GetHistory() noexcept { return m_history; }

    // Why a profile cannot have that name, for the user. Empty: it can. ignored: the profile that is being renamed.
    std::string CheckProfileName(std::string_view name, std::string_view ignored = {}) const;

    // A step of undo each one. The names must be valid (asserted): CheckProfileName, and those of existing profiles.
    void AddProfile(std::string name, assetmeta::CookPlatform platform);
    void DuplicateProfile(std::string_view profile, std::string name); // With its settings of every type.
    void RenameProfile(std::string_view profile, std::string name); // Its settings of the project go with it.
    void RemoveProfile(std::string_view profile); // And its settings of the project.

    bool IsModified() const { return m_draft != m_saved; }

    std::vector<std::string> GetSavedProfiles() const; // The names that the file has: those that can be cooked.

    // The name that a profile of the file has now, to follow the one that the user has chosen. Empty: it was removed. Before
    // Apply, after which both are the same.
    std::string FindCurrentName(std::string_view savedName) const;

    // false, with the reasons in errors and everything still modified, if the file changed in the disk or cannot be written.
    bool Apply(std::vector<std::string>& errors);

private:
    CookPolicyDocument(const core::TypeRegistry& types, SettingsTextFile file, assetmeta::CookPolicy policy);

    void Commit(std::string label, CookPolicyDraft before); // A ValueChangeCommand.

    const core::TypeRegistry& m_types;
    SettingsTextFile m_file;
    CookPolicyDraft m_draft;
    CookPolicyDraft m_saved; // As it is in the disk.
    UndoHistory m_history; // Its commands use m_draft and m_source. Cleared by Apply.
    PropertyEditSession m_session{m_history};
    CookPolicyPropertySource m_source;
};

} // namespace reality::editor
