#include <RealityEngine/Transform/LayerFile.h>

#include <RealityEngine/Transform/LayerMask.h>
#include <RealityEngine/Transform/LayerRegistry.h>

#include <RealityCore/Config/IniDocument.h>

#include <charconv>
#include <cstdint>

namespace reality::engine
{
namespace
{

constexpr std::string_view kSection = "Layers";

} // namespace

void LayerFile::Read(std::string_view text, LayerRegistry& layers, std::vector<std::string>& errors)
{
    for (const auto& [key, name] : core::IniDocument::Parse(text).GetEntries(kSection))
    {
        std::uint8_t layer = 0;
        const char* const end = key.data() + key.size();
        const auto [parsed, result] = std::from_chars(key.data(), end, layer);
        if (result != std::errc() || parsed != end || layer >= LayerMask::kLayerCount)
        {
            errors.push_back("\"" + key + "\" is not a layer");
        }
        else if (name.empty() || !layers.SetName(layer, name))
        {
            errors.push_back("layer " + key + ": the name is empty or that of another layer");
        }
    }
}

std::string LayerFile::Write(const LayerRegistry& layers, std::string_view previous)
{
    core::IniDocument document = core::IniDocument::Parse(previous);
    for (std::uint8_t layer = 0; layer < LayerMask::kLayerCount; ++layer)
    {
        const std::string key = std::to_string(layer);
        const std::string_view name = layers.GetName(layer);
        if (name.empty())
        {
            document.Remove(kSection, key);
        }
        else if (document.Find(kSection, key) != name)
        {
            document.Set(kSection, key, name);
        }
    }
    return document.ToText();
}

} // namespace reality::engine
