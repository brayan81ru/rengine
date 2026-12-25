#include <RealityEditor/Thumbnails/ThumbnailKey.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityEditor/Assets/AssetCatalogEntry.h>

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace reality::editor
{
namespace
{

// What ThumbnailStage reads. A change of one of them is another image.
constexpr std::array kStageCVars{
    "sys.Editor.Preview.Sky",           "sys.Editor.Preview.SkyIntensity", "sys.Editor.Preview.SunIlluminance",
    "sys.Editor.Preview.Ev100",         "sys.Editor.Preview.GroundSize",   "sys.Editor.Primitives",
    "sys.Editor.Thumbnails.Size",       "sys.Editor.Thumbnails.FontText",
};

// Their hash, computed again only when one changes: some are strings, and every visible card asks in every frame.
struct StageHash
{
    std::uint64_t Get()
    {
        core::CVarRegistry& registry = core::CVarRegistry::Get();
        if (subscriptions.empty())
        {
            for (const char* const name : kStageCVars)
            {
                if (const core::ICVar* const cvar = registry.Find(name))
                {
                    subscriptions.push_back(
                        registry.Subscribe(*cvar, [this](const core::ICVar&) { value = 0; }));
                }
            }
        }
        if (value == 0)
        {
            std::string text;
            for (const char* const name : kStageCVars)
            {
                if (const core::ICVar* const cvar = registry.Find(name))
                {
                    std::visit(
                        [&text](const auto& read) {
                            if constexpr (std::is_same_v<std::decay_t<decltype(read)>, std::string>)
                            {
                                text += read;
                            }
                            else
                            {
                                text += std::to_string(read);
                            }
                        },
                        cvar->GetValue());
                }
                text += '\n';
            }
            value = std::max<std::uint64_t>(core::Fnv1a64::Hash(text), 1);
        }
        return value;
    }

    std::uint64_t value = 0; // 0: to be computed.
    std::vector<core::CVarSubscription> subscriptions{};
};

} // namespace

ThumbnailKey ThumbnailKey::Make(const AssetCatalogEntry& entry)
{
    if (entry.m_cookedHash == 0)
    {
        return {};
    }
    static StageHash stage;
    const std::array<std::uint64_t, 4> values{kVersion, static_cast<std::uint64_t>(entry.m_type), entry.m_cookedHash,
                                              stage.Get()};
    return {std::max<std::uint64_t>(core::Fnv1a64::Hash(std::as_bytes(std::span(values))), 1)};
}

} // namespace reality::editor
