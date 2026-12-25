#include <RealityEditor/Project/ProjectPropertySource.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/CVarText.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Project/ProjectFile.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityEditor/Console/CVarList.h>
#include <RealityEditor/Project/ProjectSettingsData.h>
#include <RealityEditor/Properties/PropertyAddress.h>

#include <charconv>
#include <cmath>
#include <memory>
#include <optional>
#include <utility>
#include <variant>

namespace reality::editor
{
namespace
{

using core::PropertyMetadata;

template <class T>
PropertyValue MakeValue(const core::TypeRegistry& types, T value)
{
    auto owner = std::make_shared<T>(std::move(value));
    void* const pointer = owner.get();
    return {types.Find<T>(), std::move(owner), pointer};
}

PropertyValue MakeCVarValue(const core::TypeRegistry& types, core::CVarValue value)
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

std::optional<std::size_t> FindLayer(std::string_view component) noexcept
{
    if (!component.starts_with(ProjectPropertySource::kLayerPrefix))
    {
        return std::nullopt;
    }
    component.remove_prefix(ProjectPropertySource::kLayerPrefix.size());
    std::size_t layer = 0;
    const char* const end = component.data() + component.size();
    const auto [parsed, error] = std::from_chars(component.data(), end, layer);
    return error == std::errc() && parsed == end && layer < engine::LayerMask::kLayerCount ? std::optional(layer)
                                                                                            : std::nullopt;
}

// What a CVar does not say about its numbers. Those of the compilation of shaders, which have their own group.
struct NumberRange
{
    std::string_view name{};
    double min = 0.0;
    std::optional<double> max{};
    std::string_view unit{};
};

constexpr NumberRange kRanges[] = {
    {"r.Pipelines.CreationMode", 0.0, 1.0},
    {"r.Pipelines.ScreenDelay", 0.0, {}, "s"},
    {"r.Pipelines.LoadingWorkers", 0.0},
    {"r.Pipelines.PlayingWorkers", 0.0},
    {"r.PipelineCache.SaveInterval", 0.0, {}, "s"},
    {"r.PipelineCache.MaxMegabytes", 0.0, {}, "MB"},
};

// Empty: not the address of a CVar.
std::string_view CVarName(std::string_view component) noexcept
{
    return component.starts_with(ProjectPropertySource::kCVarPrefix)
        ? component.substr(ProjectPropertySource::kCVarPrefix.size())
        : std::string_view();
}

const char* LayerName(core::CVarLayer layer) noexcept
{
    switch (layer)
    {
    case core::CVarLayer::Default: return "The default";
    case core::CVarLayer::Project: return "The project";
    case core::CVarLayer::Scalability: return "The scalability profile";
    case core::CVarLayer::User: return "The setting of the user";
    case core::CVarLayer::CommandLine: return "The command line";
    case core::CVarLayer::Runtime: return "A value set while running";
    }
    return "Another layer";
}

} // namespace

ProjectPropertySource::ProjectPropertySource(core::CVarRegistry& cvars, ProjectSettingsData& data)
    : m_cvars(cvars)
    , m_data(data)
    , m_descriptions(cvars)
{
    m_types.Freeze();
}

PropertyDescription ProjectPropertySource::Describe(const PropertyAddress& address) const
{
    if (!address.m_path.empty())
    {
        return {};
    }
    const std::string_view cvarName = CVarName(address.m_component);
    const core::ICVar* const cvar = cvarName.empty() ? nullptr : m_cvars.Find(cvarName);
    const std::optional<std::size_t> layer = FindLayer(address.m_component);
    if (cvar == nullptr && !layer && address.m_component != kName)
    {
        return {};
    }
    const core::TypeInfo* const type =
        cvar != nullptr ? FindType(m_types, cvar->GetType()) : m_types.Find<std::string>();
    auto found = m_metadata.find(address.m_component);
    if (found == m_metadata.end())
    {
        core::Metadata metadata;
        const auto set = [&metadata](std::string_view key, core::MetadataValue value) {
            metadata.insert_or_assign(std::string(key), std::move(value));
        };
        if (cvar != nullptr)
        {
            const PropertyDescription base = m_descriptions.Describe({std::string(cvarName), {}});
            metadata = *base.m_metadata;
            // It is edited here, and used by the next start.
            metadata.erase(std::string(PropertyMetadata::kReadOnly));
            set(PropertyMetadata::kDisplayName, CVarList::MakeRow(*cvar).label);
            std::string help = std::string(cvar->GetHelp()) + "\n\nCVar: " + std::string(cvarName);
            if (core::HasFlag(cvar->GetFlags(), core::CVarFlags::StartupOnly))
            {
                help += "\nNeeds a restart of the editor.";
            }
            set(PropertyMetadata::kTooltip, std::move(help));
            for (const NumberRange& range : kRanges)
            {
                if (range.name != cvarName)
                {
                    continue;
                }
                set(PropertyMetadata::kMin, range.min);
                if (range.max)
                {
                    set(PropertyMetadata::kMax, *range.max);
                }
                if (!range.unit.empty())
                {
                    set(PropertyMetadata::kUnit, std::string(range.unit));
                }
            }
        }
        else if (layer)
        {
            set(PropertyMetadata::kDisplayName, "Layer " + std::to_string(*layer));
        }
        else
        {
            set(PropertyMetadata::kDisplayName, std::string(kName));
            set(PropertyMetadata::kTooltip, std::string("Shown to the user, and the name of the deployed game."));
        }
        found = m_metadata.emplace(address.m_component, std::move(metadata)).first;
    }
    const std::string_view key = found->first;
    return {type, &found->second, cvar != nullptr ? key.substr(kCVarPrefix.size()) : key};
}

PropertyValue ProjectPropertySource::Read(PropertyObject, const PropertyAddress& address) const
{
    if (!address.m_path.empty())
    {
        return {};
    }
    if (address.m_component == kName)
    {
        return MakeValue(m_types, m_data.m_name);
    }
    if (const auto layer = FindLayer(address.m_component))
    {
        return MakeValue(m_types, m_data.m_layers[*layer]);
    }
    const std::string_view name = CVarName(address.m_component);
    const core::ICVar* const cvar = name.empty() ? nullptr : m_cvars.Find(name);
    if (cvar == nullptr)
    {
        return {};
    }
    const auto found = m_data.m_cvars.find(name);
    return MakeCVarValue(m_types, found != m_data.m_cvars.end() ? found->second : cvar->GetDefaultValue());
}

PropertyValue ProjectPropertySource::ReadDefault(const PropertyAddress& address) const
{
    if (address.m_component == kName)
    {
        return MakeValue(m_types, std::string("Untitled"));
    }
    if (const auto layer = FindLayer(address.m_component))
    {
        return MakeValue(m_types, std::string(*layer == 0 ? "Default" : ""));
    }
    const std::string_view name = CVarName(address.m_component);
    const core::ICVar* const cvar = name.empty() ? nullptr : m_cvars.Find(name);
    return cvar != nullptr ? MakeCVarValue(m_types, cvar->GetDefaultValue()) : PropertyValue{};
}

PropertyWriteResult ProjectPropertySource::Write(PropertyObject object, const PropertyAddress& address,
                                                 const PropertyValue& value, std::uint8_t)
{
    if (!address.m_path.empty())
    {
        return PropertyWriteResult::NotFound;
    }
    const std::string* const text = value.Get<std::string>();
    if (address.m_component == kName)
    {
        if (text == nullptr || !core::ProjectFile::IsValidName(*text))
        {
            return PropertyWriteResult::Rejected;
        }
        m_data.m_name = *text;
        return PropertyWriteResult::Success;
    }
    if (const auto layer = FindLayer(address.m_component))
    {
        if (text == nullptr || text->find_first_of("\r\n") != std::string::npos)
        {
            return PropertyWriteResult::Rejected;
        }
        for (std::size_t i = 0; i < m_data.m_layers.size(); ++i)
        {
            if (i != *layer && !text->empty() && m_data.m_layers[i] == *text)
            {
                return PropertyWriteResult::Rejected;
            }
        }
        m_data.m_layers[*layer] = *text;
        return PropertyWriteResult::Success;
    }
    const std::string_view name = CVarName(address.m_component);
    const core::ICVar* const cvar = name.empty() ? nullptr : m_cvars.Find(name);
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
    else if (const float* const real = value.Get<float>(); real != nullptr && std::isfinite(*real))
    {
        written = *real;
    }
    else if (text != nullptr)
    {
        written = *text;
    }
    else
    {
        return PropertyWriteResult::Rejected;
    }
    if (written.index() != static_cast<std::size_t>(cvar->GetType()))
    {
        return PropertyWriteResult::Rejected;
    }
    m_data.m_cvars.insert_or_assign(std::string(name), std::move(written));
    return PropertyWriteResult::Success;
}

bool ProjectPropertySource::IsReadOnly(PropertyObject object, const PropertyAddress& address) const
{
    return CanOverride(object, address) && !IsOverridden(object, address);
}

bool ProjectPropertySource::CanOverride(PropertyObject, const PropertyAddress& address) const
{
    const std::string_view name = CVarName(address.m_component);
    return !name.empty() && address.m_path.empty() && m_cvars.Find(name) != nullptr;
}

bool ProjectPropertySource::IsOverridden(PropertyObject object, const PropertyAddress& address) const
{
    return CanOverride(object, address) && m_data.m_cvars.contains(CVarName(address.m_component));
}

void ProjectPropertySource::SetOverridden(PropertyObject object, const PropertyAddress& address, bool isOverridden)
{
    if (!CanOverride(object, address) || IsOverridden(object, address) == isOverridden)
    {
        return;
    }
    const std::string name(CVarName(address.m_component));
    if (isOverridden)
    {
        m_data.m_cvars.emplace(name, m_cvars.Find(name)->GetDefaultValue());
    }
    else
    {
        m_data.m_cvars.erase(name);
    }
}

std::string ProjectPropertySource::GetOrigin(PropertyObject object, const PropertyAddress& address) const
{
    if (!CanOverride(object, address))
    {
        return {};
    }
    return IsOverridden(object, address) ? "From: project" : "From: default";
}

std::string ProjectPropertySource::GetLimit(PropertyObject object, const PropertyAddress& address) const
{
    if (!CanOverride(object, address))
    {
        return {};
    }
    const std::string_view name = CVarName(address.m_component);
    const auto layer = m_cvars.GetActiveLayer(name);
    if (!layer || *layer <= core::CVarLayer::Project)
    {
        return {};
    }
    return std::string(LayerName(*layer)) + " overrides it: "
        + core::CVarText::Format(m_cvars.Find(name)->GetValue()) + " is used";
}

} // namespace reality::editor
