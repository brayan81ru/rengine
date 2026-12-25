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

std::string LayerFile::Write(const LayerRegistry& layers)
{
    core::IniDocument document;
    for (std::uint8_t layer = 0; layer < LayerMask::kLayerCount; ++layer)
    {
        if (const std::string_view name = layers.GetName(layer); !name.empty())
        {
            document.Set(kSection, std::to_string(layer), name);
        }
    }
    return document.ToText();
}

} // namespace reality::engine
