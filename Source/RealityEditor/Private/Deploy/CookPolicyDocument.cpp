#include <RealityEditor/Deploy/CookPolicyDocument.h>

#include <RealityAssetMeta/CookPolicyFile.h>
#include <RealityCore/Assert/Assert.h>
#include <RealityEditor/Commands/ValueChangeCommand.h>

#include <algorithm>
#include <system_error>
#include <utility>

namespace reality::editor
{
namespace
{

bool IsSameIgnoringCase(std::string_view a, std::string_view b) noexcept
{
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
    return std::ranges::equal(a, b, [&lower](char x, char y) { return lower(x) == lower(y); });
}

std::size_t IndexOf(const assetmeta::CookPolicy& policy, std::string_view name) noexcept
{
    std::size_t index = 0;
    while (index < policy.m_profiles.size() && policy.m_profiles[index].m_name != name)
    {
        ++index;
    }
    return index;
}

std::vector<std::string> NamesOf(const assetmeta::CookPolicy& policy)
{
    std::vector<std::string> names;
    for (const assetmeta::CookProfile& profile : policy.m_profiles)
    {
        names.push_back(profile.m_name);
    }
    return names;
}

std::size_t ByteSizeOf(const CookPolicyDraft& draft) noexcept
{
    return draft.m_policy.m_profiles.size() * 2 * sizeof(assetmeta::CookProfile)
        + draft.m_policy.m_layers.size() * 4 * sizeof(assetmeta::CookSettingsPatch);
}

} // namespace

CookPolicyDocument::CookPolicyDocument(const core::TypeRegistry& types, SettingsTextFile file,
                                       assetmeta::CookPolicy policy)
    : m_types(types)
    , m_file(std::move(file))
    , m_draft{std::move(policy), {}}
    , m_source(types, m_draft.m_policy)
{
    m_draft.m_savedNames = NamesOf(m_draft.m_policy);
    m_saved = m_draft;
}

std::unique_ptr<CookPolicyDocument> CookPolicyDocument::Open(const core::TypeRegistry& types,
                                                             std::filesystem::path file,
                                                             std::vector<std::string>& errors)
{
    SettingsTextFile text(std::move(file));
    std::string error;
    if (!text.Read(error))
    {
        errors.push_back(std::move(error));
        return nullptr;
    }
    std::optional<assetmeta::CookPolicy> policy = assetmeta::CookPolicy{};
    std::error_code missing;
    if (std::filesystem::exists(text.GetPath(), missing))
    {
        policy = assetmeta::CookPolicyFile::Read(types, text.GetText(), errors);
    }
    if (!policy)
    {
        return nullptr;
    }
    return std::unique_ptr<CookPolicyDocument>(new CookPolicyDocument(types, std::move(text), std::move(*policy)));
}

std::string CookPolicyDocument::CheckProfileName(std::string_view name, std::string_view ignored) const
{
    if (!assetmeta::CookPolicyFile::IsValidProfileName(name))
    {
        return "Up to 64 characters: letters, digits, spaces, _ and -";
    }
    for (const assetmeta::CookProfile& profile : m_draft.m_policy.m_profiles)
    {
        if (profile.m_name != ignored && IsSameIgnoringCase(profile.m_name, name))
        {
            return "There is already a profile with that name";
        }
    }
    return {};
}

void CookPolicyDocument::Commit(std::string label, CookPolicyDraft before)
{
    if (m_draft == before)
    {
        return;
    }
    const std::size_t size = ByteSizeOf(before);
    m_history.Push(std::move(label),
                   std::make_unique<ValueChangeCommand<CookPolicyDraft>>(m_draft, std::move(before), size));
}

void CookPolicyDocument::AddProfile(std::string name, assetmeta::CookPlatform platform)
{
    REALITY_ASSERT(CheckProfileName(name).empty());
    m_session.Finish();
    CookPolicyDraft before = m_draft;
    const std::string label = "New Profile " + name;
    m_draft.m_policy.m_profiles.push_back({std::move(name), platform});
    m_draft.m_savedNames.emplace_back();
    Commit(label, std::move(before));
}

void CookPolicyDocument::DuplicateProfile(std::string_view profile, std::string name)
{
    const std::size_t index = IndexOf(m_draft.m_policy, profile);
    REALITY_ASSERT(index < m_draft.m_policy.m_profiles.size() && CheckProfileName(name).empty());
    m_session.Finish();
    CookPolicyDraft before = m_draft;
    const std::string source(profile);
    for (auto& [kind, layers] : m_draft.m_policy.m_layers)
    {
        if (const auto found = layers.m_profiles.find(source); found != layers.m_profiles.end())
        {
            const assetmeta::CookSettingsPatch patch = found->second;
            layers.m_profiles.insert_or_assign(name, patch);
        }
    }
    const assetmeta::CookPlatform platform = m_draft.m_policy.m_profiles[index].m_platform;
    m_draft.m_policy.m_profiles.push_back({name, platform});
    m_draft.m_savedNames.emplace_back();
    Commit("Duplicate Profile " + source, std::move(before));
}

void CookPolicyDocument::RenameProfile(std::string_view profile, std::string name)
{
    const std::size_t index = IndexOf(m_draft.m_policy, profile);
    REALITY_ASSERT(index < m_draft.m_policy.m_profiles.size() && CheckProfileName(name, profile).empty());
    m_session.Finish();
    CookPolicyDraft before = m_draft;
    const std::string source(profile);
    for (auto& [kind, layers] : m_draft.m_policy.m_layers)
    {
        if (auto node = layers.m_profiles.extract(source))
        {
            node.key() = name;
            layers.m_profiles.insert(std::move(node));
        }
    }
    m_draft.m_policy.m_profiles[index].m_name = std::move(name);
    Commit("Rename Profile " + source, std::move(before));
}

void CookPolicyDocument::RemoveProfile(std::string_view profile)
{
    const std::size_t index = IndexOf(m_draft.m_policy, profile);
    REALITY_ASSERT(index < m_draft.m_policy.m_profiles.size());
    m_session.Finish();
    CookPolicyDraft before = m_draft;
    const std::string source(profile);
    auto& importers = m_draft.m_policy.m_layers;
    for (auto at = importers.begin(); at != importers.end();)
    {
        assetmeta::CookLayers& layers = at->second;
        layers.m_profiles.erase(source);
        const bool isEmpty = layers.m_base.IsEmpty() && layers.m_platforms.empty() && layers.m_profiles.empty();
        at = isEmpty ? importers.erase(at) : std::next(at);
    }
    m_draft.m_policy.m_profiles.erase(m_draft.m_policy.m_profiles.begin() + static_cast<std::ptrdiff_t>(index));
    m_draft.m_savedNames.erase(m_draft.m_savedNames.begin() + static_cast<std::ptrdiff_t>(index));
    Commit("Remove Profile " + source, std::move(before));
}

std::vector<std::string> CookPolicyDocument::GetSavedProfiles() const
{
    return NamesOf(m_saved.m_policy);
}

std::string CookPolicyDocument::FindCurrentName(std::string_view savedName) const
{
    for (std::size_t i = 0; i < m_draft.m_savedNames.size(); ++i)
    {
        if (!savedName.empty() && m_draft.m_savedNames[i] == savedName)
        {
            return m_draft.m_policy.m_profiles[i].m_name;
        }
    }
    return {};
}

bool CookPolicyDocument::Apply(std::vector<std::string>& errors)
{
    m_session.Finish();
    if (!IsModified())
    {
        return true;
    }
    std::string error;
    if (!m_file.Write(assetmeta::CookPolicyFile::Write(m_types, m_draft.m_policy), error))
    {
        errors.push_back(std::move(error));
        return false;
    }
    // The steps of undo say which names the file had, which is not so any more.
    m_history.Clear();
    m_draft.m_savedNames = NamesOf(m_draft.m_policy);
    m_saved = m_draft;
    return true;
}

} // namespace reality::editor
