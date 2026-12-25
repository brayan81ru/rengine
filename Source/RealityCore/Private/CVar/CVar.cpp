#include <RealityCore/CVar/CVar.h>

#include <utility>

namespace reality::core
{
namespace
{

template <CVarValueType T>
constexpr CVarType TypeOf() noexcept
{
    if constexpr (std::same_as<T, bool>)
    {
        return CVarType::Bool;
    }
    else if constexpr (std::same_as<T, std::int32_t>)
    {
        return CVarType::Int;
    }
    else if constexpr (std::same_as<T, float>)
    {
        return CVarType::Float;
    }
    else
    {
        return CVarType::String;
    }
}

} // namespace

template <CVarValueType T>
CVar<T>::CVar(const char* name, T defaultValue, const char* help, CVarFlags flags, CVarRegistry& registry)
    : CVar(PrivateTag{}, name, std::move(defaultValue), help, flags, std::nullopt, registry)
{
}

template <CVarValueType T>
CVar<T>::CVar(const char* name, T defaultValue, const char* help, CVarFlags flags, const CVarRange& range,
              CVarRegistry& registry)
    : CVar(PrivateTag{}, name, std::move(defaultValue), help, flags, std::optional(range), registry)
{
}

template <CVarValueType T>
CVar<T>::CVar(PrivateTag, const char* name, T defaultValue, const char* help, CVarFlags flags,
              std::optional<CVarRange> range, CVarRegistry& registry)
    : m_name(name)
    , m_help(help)
    , m_flags(flags)
    , m_range(range)
    , m_defaultValue(defaultValue)
    , m_value(std::move(defaultValue))
    , m_registry(&registry)
{
    // Last: from here on other threads can reach this object through the registry.
    m_registry->Register(*this);
}

template <CVarValueType T>
CVar<T>::~CVar()
{
    m_registry->Unregister(*this);
}

template <CVarValueType T>
CVarSetResult CVar<T>::Set(T value, CVarLayer layer)
{
    return m_registry->Set(*this, CVarValue(std::in_place_type<T>, std::move(value)), layer);
}

template <CVarValueType T>
std::string_view CVar<T>::GetName() const noexcept
{
    return m_name;
}

template <CVarValueType T>
std::string_view CVar<T>::GetHelp() const noexcept
{
    return m_help;
}

template <CVarValueType T>
CVarType CVar<T>::GetType() const noexcept
{
    return TypeOf<T>();
}

template <CVarValueType T>
CVarFlags CVar<T>::GetFlags() const noexcept
{
    return m_flags;
}

template <CVarValueType T>
const CVarRange* CVar<T>::GetRange() const noexcept
{
    return m_range ? &*m_range : nullptr;
}

template <CVarValueType T>
CVarValue CVar<T>::GetValue() const
{
    return CVarValue(std::in_place_type<T>, m_value.Load());
}

template <CVarValueType T>
CVarValue CVar<T>::GetDefaultValue() const
{
    return CVarValue(std::in_place_type<T>, m_defaultValue);
}

template <CVarValueType T>
void CVar<T>::StoreValue(const CVarValue& value)
{
    m_value.Store(std::get<T>(value));
}

template class CVar<bool>;
template class CVar<std::int32_t>;
template class CVar<float>;
template class CVar<std::string>;

} // namespace reality::core
