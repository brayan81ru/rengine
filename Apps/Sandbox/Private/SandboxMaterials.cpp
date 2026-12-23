#include "SandboxMaterials.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityEngine/Console/ConsoleArguments.h>
#include <RealityEngine/Console/ConsoleCommands.h>
#include <RealityEngine/Console/ConsoleOutput.h>
#include <RealityEngine/RenderBridge/MaterialParameters.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <numbers>
#include <string>

namespace reality::sandbox
{

namespace
{

core::CVar<float> CVarPulseSpeed("sys.Sandbox.Materials.PulseSpeed", 0.5f,
                                 "Cycles per second of the material that glows. 0 stops it.");
core::CVar<float> CVarPulseLuminance("sys.Sandbox.Materials.PulseLuminance", 40.0f,
                                     "Highest luminance of the material that glows, cd/m2.");

constexpr core::AssetId kGlow = core::AssetId::FromPath("Materials/PaintGlow.rmat");
const glm::vec3 kGlowColor(1.0f, 0.35f, 0.05f);

void SetFromConsole(engine::MaterialParameters& parameters, const engine::ConsoleArguments& arguments,
                    engine::ConsoleOutput& output)
{
    const std::size_t count = arguments.values.size() < 2 ? 0 : arguments.values.size() - 2;
    glm::vec4 value(0.0f);
    bool isValid = count >= 1 && count <= 4 && !arguments.values[0].empty() && !arguments.values[1].empty();
    for (std::size_t i = 0; isValid && i < count; ++i)
    {
        const std::string& text = arguments.values[i + 2];
        char* end = nullptr;
        const float component = std::strtof(text.c_str(), &end);
        isValid = !text.empty() && end == text.c_str() + text.size() && std::isfinite(component);
        value[static_cast<glm::length_t>(i)] = component;
    }
    if (!isValid)
    {
        output.Add(core::LogLevel::Error, "Usage: material.set Materials/Paint.rmat BaseColorFactor 0 1 0 1");
        return;
    }
    const core::AssetId material = core::AssetId::FromPath(arguments.values[0]);
    const std::string& name = arguments.values[1];
    switch (count)
    {
    case 1:
        parameters.Set(material, name, value.x);
        break;
    case 2:
        parameters.Set(material, name, glm::vec2(value));
        break;
    case 3:
        parameters.Set(material, name, glm::vec3(value));
        break;
    default:
        parameters.Set(material, name, value);
        break;
    }
}

} // namespace

SandboxMaterials::SandboxMaterials(engine::MaterialParameters& parameters) noexcept
    : m_parameters(parameters)
{
}

void SandboxMaterials::RegisterCommands(engine::ConsoleCommands& commands)
{
    commands.Add({"material.set", "<material> <parameter> <1 to 4 numbers> changes a material, and its instances",
                  [this](const engine::ConsoleArguments& arguments, engine::ConsoleOutput& output)
                  { SetFromConsole(m_parameters, arguments, output); }});
    commands.Add({"material.reset", "<material> gives it back the values of its file",
                  [this](const engine::ConsoleArguments& arguments, engine::ConsoleOutput&)
                  { m_parameters.Reset(core::AssetId::FromPath(arguments.rest)); }});
}

void SandboxMaterials::Update(float seconds)
{
    const double phase = m_phase + static_cast<double>(seconds) * static_cast<double>(CVarPulseSpeed.Get());
    m_phase = phase - std::floor(phase);
    const auto level = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * m_phase));
    m_parameters.Set(kGlow, core::CorePbrMaterial::kBaseColorFactor, glm::vec4(kGlowColor * level, 1.0f));
    m_parameters.Set(kGlow, core::CorePbrMaterial::kEmissiveFactor,
                     kGlowColor * (level * std::max(CVarPulseLuminance.Get(), 0.0f)));
}

} // namespace reality::sandbox
