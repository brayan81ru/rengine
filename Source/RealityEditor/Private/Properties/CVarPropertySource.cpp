#include <RealityEditor/Properties/CVarPropertySource.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityEditor/Properties/PropertyAddress.h>

#include <cmath>
#include <memory>
#include <utility>
#include <variant>

namespace reality::editor
{
namespace
{

template <class T>
PropertyValue MakeValue(const core::TypeRegistry& types, T value)
{
    auto owner = std::make_shared<T>(std::move(value));
    void* const pointer = owner.get();
    return {types.Find<T>(), std::move(owner), pointer};
}

PropertyValue MakeValue(const core::TypeRegistry& types, core::CVarValue value)
{
    return std::visit([&types](auto& alternative) { return MakeValue(types, std::move(alternative)); }, value);
}

const core::TypeInfo* FindType(const core::TypeRegistry& types, core::CVarType type) noexcept
{
    switch (type)
    {
    case core::CVarType::Bool: return types.Find<bool>();
    case core::CVarType::Int: return types.Find<std::int32_t>();
    case core::CVarType::Float: return types.Find<float>();
    case core::CVarType::String: return types.Find<std::string>();
    }
    return nullptr;
}

core::Metadata MakeMetadata(const core::ICVar& cvar)
{
    using core::PropertyMetadata;
    core::Metadata metadata;
    const auto add = [&metadata](std::string_view key, core::MetadataValue value) {
        metadata.insert_or_assign(std::string(key), std::move(value));
    };
    add(PropertyMetadata::kTooltip, std::string(cvar.GetHelp()));
    if (core::HasFlag(cvar.GetFlags(), core::CVarFlags::StartupOnly))
    {
        add(PropertyMetadata::kReadOnly, true);
    }
    if (const core::CVarRange* const range = cvar.GetRange())
    {
        if (std::isfinite(range->m_min))
        {
            add(PropertyMetadata::kMin, range->m_min);
        }
        if (std::isfinite(range->m_max))
        {
            add(PropertyMetadata::kMax, range->m_max);
        }
        if (range->m_step > 0.0)
        {
            add(PropertyMetadata::kStep, range->m_step);
        }
        if (range->m_unit != nullptr)
        {
            add(PropertyMetadata::kUnit, std::string(range->m_unit));
        }
    }
    return metadata;
}

} // namespace

CVarPropertySource::CVarPropertySource(core::CVarRegistry& cvars)
    : m_cvars(cvars)
{
    m_types.Freeze();
}

PropertyDescription CVarPropertySource::Describe(const PropertyAddress& address) const
{
    const core::ICVar* const cvar = address.m_path.empty() ? m_cvars.Find(address.m_component) : nullptr;
    if (cvar == nullptr)
    {
        return {};
    }
    auto found = m_entries.find(address.m_component);
    if (found == m_entries.end())
    {
        found = m_entries.emplace(address.m_component, Entry{address.m_component, MakeMetadata(*cvar)}).first;
    }
    const Entry& entry = found->second;
    return {FindType(m_types, cvar->GetType()), &entry.metadata, entry.name};
}

PropertyValue CVarPropertySource::Read(PropertyObject, const PropertyAddress& address) const
{
    const core::ICVar* const cvar = address.m_path.empty() ? m_cvars.Find(address.m_component) : nullptr;
    return cvar != nullptr ? MakeValue(m_types, cvar->GetValue()) : PropertyValue{};
}

PropertyValue CVarPropertySource::ReadDefault(const PropertyAddress& address) const
{
    const core::ICVar* const cvar = address.m_path.empty() ? m_cvars.Find(address.m_component) : nullptr;
    return cvar != nullptr ? MakeValue(m_types, cvar->GetDefaultValue()) : PropertyValue{};
}

PropertyWriteResult CVarPropertySource::Write(PropertyObject object, const PropertyAddress& address,
                                              const PropertyValue& value, std::uint8_t)
{
    const core::ICVar* const cvar = address.m_path.empty() ? m_cvars.Find(address.m_component) : nullptr;
    if (cvar == nullptr)
    {
        return PropertyWriteResult::NotFound;
    }
    if (IsReadOnly(object, address))
    {
        return PropertyWriteResult::ReadOnly;
    }
    core::CVarValue written;
    if (const bool* const flag = value.Get<bool>())
    {
        written = *flag;
    }
    else if (const std::int32_t* const number = value.Get<std::int32_t>())
    {
        written = *number;
    }
    else if (const float* const real = value.Get<float>())
    {
        written = *real;
    }
    else if (const std::string* const text = value.Get<std::string>())
    {
        written = *text;
    }
    else
    {
        return PropertyWriteResult::Rejected;
    }
    switch (m_cvars.Set(address.m_component, written, core::CVarLayer::Runtime))
    {
    case core::CVarSetResult::Applied:
    case core::CVarSetResult::Shadowed: return PropertyWriteResult::Success;
    case core::CVarSetResult::NotFound: return PropertyWriteResult::NotFound;
    case core::CVarSetResult::InvalidValue: return PropertyWriteResult::Rejected;
    case core::CVarSetResult::Rejected: return PropertyWriteResult::ReadOnly;
    }
    return PropertyWriteResult::Rejected;
}

bool CVarPropertySource::IsReadOnly(PropertyObject, const PropertyAddress& address) const
{
    const core::ICVar* const cvar = m_cvars.Find(address.m_component);
    return cvar != nullptr && core::HasFlag(cvar->GetFlags(), core::CVarFlags::StartupOnly);
}

} // namespace reality::editor
