#include <RealityAssetMeta/CookSettingsPatch.h>

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <ReflectedValue.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Reflection/PropertyPath.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/TypeRegistry.h>

#include <algorithm>

namespace reality::assetmeta
{

namespace
{

// Clear has no registry: the reflection of the settings never changes, so one of this module serves.
const core::TypeRegistry& OwnTypes()
{
    static const auto registry = [] {
        auto types = std::make_unique<core::TypeRegistry>();
        AssetMetaTypes::Register(*types);
        types->Freeze();
        return types;
    }();
    return *registry;
}

// Copies the leaf at path. false if there is no such leaf.
bool CopyLeaf(const core::TypeRegistry& types, std::string_view path, AssetCookSettings& target,
              const AssetCookSettings& source)
{
    const core::TypeInfo* const type = AssetMetaTypes::GetType(types, target);
    if (type == nullptr || source.index() != target.index())
    {
        return false;
    }
    AssetCookSettings& readable = const_cast<AssetCookSettings&>(source); // Only read.
    const core::PropertyTarget from = core::PropertyPath::Find(*type, AssetMetaTypes::GetData(readable), path);
    const core::PropertyTarget to = core::PropertyPath::Find(*type, AssetMetaTypes::GetData(target), path);
    if (to.m_type == nullptr || to.m_type->m_kind == core::TypeKind::Struct)
    {
        return false;
    }
    ReflectedValue::Copy(*to.m_type, to.m_value, from.m_value);
    return true;
}

} // namespace

CookSettingsPatch::CookSettingsPatch(AssetImporterKind kind)
    : m_values(AssetMetaTypes::MakeCookSettings(kind))
{
}

bool CookSettingsPatch::Has(std::string_view path) const noexcept
{
    return std::binary_search(m_paths.begin(), m_paths.end(), path);
}

bool CookSettingsPatch::Set(const core::TypeRegistry& types, std::string_view path, const AssetCookSettings& source)
{
    if (!CopyLeaf(types, path, m_values, source))
    {
        return false;
    }
    const auto at = std::lower_bound(m_paths.begin(), m_paths.end(), path);
    if (at == m_paths.end() || *at != path)
    {
        m_paths.insert(at, std::string(path));
    }
    return true;
}

void CookSettingsPatch::Clear(std::string_view path)
{
    const auto at = std::lower_bound(m_paths.begin(), m_paths.end(), path);
    if (at == m_paths.end() || *at != path)
    {
        return;
    }
    // Back to its default, so that equal patches compare equal.
    AssetCookSettings defaults;
    std::visit([&defaults]<class T>(const T&) { defaults = T{}; }, m_values);
    CopyLeaf(OwnTypes(), path, m_values, defaults);
    m_paths.erase(at);
}

void CookSettingsPatch::ApplyTo(const core::TypeRegistry& types, AssetCookSettings& target) const
{
    REALITY_ASSERT_MSG(target.index() == m_values.index(), "The patch is of another importer");
    for (const std::string& path : m_paths)
    {
        CopyLeaf(types, path, target, m_values);
    }
}

} // namespace reality::assetmeta
