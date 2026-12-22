#pragma once

#include <RealityCore/Platform/FileSystem.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

// The SPIR-V that the build wrote for a shader, such as "Sandbox/Quad.mainVS".
inline std::vector<std::byte> ReadShader(const std::string& name)
{
    auto code = reality::core::FileSystem::ReadBinary(std::string(REALITY_SHADER_OUTPUT_DIR "/") + name + ".spv");
    REQUIRE_MESSAGE(code.has_value(), name);
    return std::move(*code);
}
