#pragma once

#include <string_view>

namespace reality::sandbox
{

// A light under which the whole way is measured.
struct BenchmarkScenario
{
    std::string_view title; // In the report, which is in Spanish as the rest of the documentation.
    float sunElevation = 45.0f; // Degrees.
    float sunIlluminance = 100000.0f; // Lux.
    float skyIntensity = 9000.0f; // cd/m2.
    float aperture = 16.0f; // f-stops. The rest of the exposure does not change.
    bool isNight = false; // With the values of sys.Sandbox.Night in place of these ones.
};

} // namespace reality::sandbox
