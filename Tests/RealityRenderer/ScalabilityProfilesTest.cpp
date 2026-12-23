// Config/Scalability.ini against the CVars of the renderer.
#include "Shadows/CascadeSettings.h"
#include "Shadows/LocalShadowSettings.h"
#include "Shadows/ShadowFilterSettings.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Config/IniDocument.h>

#include <doctest/doctest.h>

#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace reality;

TEST_CASE("Scalability.ini: every profile has the same CVars, they exist, and High has the defaults of the code")
{
    // The library is static: this brings the CVars of these classes.
    renderer::CascadeSettings::FromCVars(8192);
    renderer::LocalShadowSettings::FromCVars(8192);
    renderer::ShadowFilterSettings::FromCVars();

    std::ifstream file(REALITY_CONFIG_DIR "/Scalability.ini", std::ios::binary);
    REQUIRE(file);
    const core::IniDocument document =
        core::IniDocument::Parse(std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()));
    CHECK(document.GetMalformedLines().empty());

    const std::vector<core::IniDocument::Entry> high = document.GetEntries("High");
    CHECK(high.size() > 10);
    core::CVarRegistry& registry = core::CVarRegistry::Get();
    for (const char* const profile : {"Low", "Medium", "High", "Epic", "Cinematic"})
    {
        CAPTURE(profile);
        const std::vector<core::IniDocument::Entry> entries = document.GetEntries(profile);
        REQUIRE(entries.size() == high.size());
        for (std::size_t i = 0; i < entries.size(); ++i)
        {
            const std::string& name = entries[i].first;
            CAPTURE(name);
            CHECK(name == high[i].first);
            const core::ICVar* const cvar = registry.Find(name);
            REQUIRE(cvar != nullptr);
            CHECK(registry.SetFromText(name, entries[i].second, core::CVarLayer::Runtime) == core::CVarSetResult::Applied);
            if (std::string(profile) == "High")
            {
                CHECK(cvar->GetValue() == cvar->GetDefaultValue());
            }
            registry.Clear(name, core::CVarLayer::Runtime);
        }
    }
}
