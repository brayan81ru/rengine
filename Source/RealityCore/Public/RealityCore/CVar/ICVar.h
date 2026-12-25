#pragma once

#include <RealityCore/CVar/CVarFlags.h>
#include <RealityCore/CVar/CVarRange.h>
#include <RealityCore/CVar/CVarValue.h>

#include <string_view>

namespace reality::core
{

// Type-erased, read-only view of a CVar for the registry, the console and callbacks.
// To modify one, use CVar<T>::Set or CVarRegistry.
//
// Lifetime: the object that defines it, normally a namespace-scope variable.
// Threads: every public function is safe from any thread.
class ICVar
{
public:
    virtual ~ICVar() = default;

    ICVar(const ICVar&) = delete;
    ICVar& operator=(const ICVar&) = delete;

    virtual std::string_view GetName() const noexcept = 0;
    virtual std::string_view GetHelp() const noexcept = 0;
    virtual CVarType GetType() const noexcept = 0;
    virtual CVarFlags GetFlags() const noexcept = 0;

    // Only for presentation; nullptr without one. Valid as long as the CVar.
    virtual const CVarRange* GetRange() const noexcept { return nullptr; }

    // Effective value.
    virtual CVarValue GetValue() const = 0;
    virtual CVarValue GetDefaultValue() const = 0;

protected:
    ICVar() = default;

private:
    friend class CVarRegistry;

    // Publishes a new effective value of the right type. Called with the registry locked.
    virtual void StoreValue(const CVarValue& value) = 0;
};

} // namespace reality::core
