#pragma once

#include <RealityCore/CVar/CVarRegistry.h>

#include <doctest/doctest.h>

// Sets a CVar as the command line would, for the duration of a test.
class ScopedCVar
{
public:
    ScopedCVar(const char* name, const reality::core::CVarValue& value)
        : m_name(name)
    {
        Set(value);
    }

    ~ScopedCVar()
    {
        reality::core::CVarRegistry::Get().Clear(m_name, reality::core::CVarLayer::CommandLine);
    }

    ScopedCVar(const ScopedCVar&) = delete;
    ScopedCVar& operator=(const ScopedCVar&) = delete;

    void Set(const reality::core::CVarValue& value)
    {
        REQUIRE(reality::core::CVarRegistry::Get().Set(m_name, value,
                                                       reality::core::CVarLayer::CommandLine) ==
                reality::core::CVarSetResult::Applied);
    }

private:
    const char* m_name;
};
