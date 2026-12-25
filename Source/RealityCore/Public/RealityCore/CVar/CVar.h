#pragma once

#include <RealityCore/CVar/CVarFlags.h>
#include <RealityCore/CVar/CVarLayer.h>
#include <RealityCore/CVar/CVarRange.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/CVarSetResult.h>
#include <RealityCore/CVar/CVarStorage.h>
#include <RealityCore/CVar/CVarValue.h>
#include <RealityCore/CVar/ICVar.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace reality::core
{

// Typed console variable. Define it at namespace scope in the .cpp that uses it, or declare it
// extern in a header to share it:
//
//   CVar<std::int32_t> CVarCsmResolution("r.Shadows.CSM.Resolution", 2048, "Texels per cascade side.");
//
// Lifetime: registered from construction to destruction. No other thread may use it by then.
// Threads: Get and Set are safe from any thread. Get is a relaxed atomic load, except for strings,
// which lock and copy: do not read those every frame.
//
// The value is whatever the user wrote: consumers must clamp it to the range they support.
// The other member functions are defined in CVar.cpp for the four instantiations below.
template <CVarValueType T>
class CVar final : public ICVar
{
public:
    // name and help are not copied and must outlive the CVar. Normally they are literals.
    CVar(const char* name, T defaultValue, const char* help, CVarFlags flags = CVarFlags::None,
         CVarRegistry& registry = CVarRegistry::Get());
    // The same, with what the editor shows of a numeric one, see CVarRange.
    CVar(const char* name, T defaultValue, const char* help, CVarFlags flags, const CVarRange& range,
         CVarRegistry& registry = CVarRegistry::Get());
    ~CVar() override;

    T Get() const { return m_value.Load(); }

    CVarSetResult Set(T value, CVarLayer layer = CVarLayer::Runtime);

    std::string_view GetName() const noexcept override;
    std::string_view GetHelp() const noexcept override;
    CVarType GetType() const noexcept override;
    CVarFlags GetFlags() const noexcept override;
    const CVarRange* GetRange() const noexcept override;
    CVarValue GetValue() const override;
    CVarValue GetDefaultValue() const override;

private:
    struct PrivateTag
    {
    };

    CVar(PrivateTag, const char* name, T defaultValue, const char* help, CVarFlags flags,
         std::optional<CVarRange> range, CVarRegistry& registry);

    void StoreValue(const CVarValue& value) override;

    const char* m_name;
    const char* m_help;
    CVarFlags m_flags;
    const std::optional<CVarRange> m_range;
    const T m_defaultValue;
    CVarStorage<T> m_value;
    CVarRegistry* m_registry;
};

extern template class CVar<bool>;
extern template class CVar<std::int32_t>;
extern template class CVar<float>;
extern template class CVar<std::string>;

} // namespace reality::core
