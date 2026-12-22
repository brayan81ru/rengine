#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

// What Filament computes for a light and a surface, in double and apart from Shaders/, to compare with it.
//
// Transcribed from Google Filament v1.82.0: shaders/src/surface_brdf.fs, surface_material.fs, surface_shading_lit.fs,
// surface_shading_model_standard.fs, surface_light_directional.fs, surface_light_indirect.fs and
// surface_ambient_occlusion.fs, with high quality and for desktop, plus libs/ibl/src/CubemapIBL.cpp and
// filament/src/ToneMapper.cpp. Copyright (C) The Android Open Source Project, Apache License 2.0
// (http://www.apache.org/licenses/LICENSE-2.0). See third_party/NOTICES.md.
//
// The engine only deviates from it when metallic is between 0 and 1: see Shaders/Core_PBR/Brdf.hlsli. The functions
// whose name has Mixture are what it does: the interpolation of what Filament gives with 0 and with 1.
class FilamentReference
{
public:
    FilamentReference() = delete;

    // MaterialInputs of Filament.
    struct Material
    {
        glm::dvec3 baseColor{1.0};
        double metallic = 0.0;
        double roughness = 1.0;
        double reflectance = 0.5;
    };

    // PixelParams of Filament.
    struct Pixel
    {
        glm::dvec3 diffuseColor{0.0};
        glm::dvec3 f0{0.0};
        double perceptualRoughness = 1.0;
        double roughness = 1.0;
        glm::dvec3 energyCompensation{1.0};
    };

    // The terms of surfaceShading, for a light of intensity 1.
    struct Shading
    {
        double distribution = 0.0;
        double visibility = 0.0;
        glm::dvec3 fresnel{0.0};
        glm::dvec3 specular{0.0}; // With the energy compensation and NoL.
        glm::dvec3 diffuse{0.0}; // With NoL.
    };

    // dfgY: the second channel of the DFG table.
    static Pixel GetPixel(const Material& material, double dfgY);
    static double GetRoughness(double perceptualRoughness); // The perceptual one, with its minimum.
    static Shading Shade(const Pixel& pixel, const glm::dvec3& n, const glm::dvec3& v, const glm::dvec3& l);
    // The light that surfaceShading gives in total.
    static glm::dvec3 ShadeMixture(const Material& material, double dfgY, const glm::dvec3& n, const glm::dvec3& v,
                                   const glm::dvec3& l);
    static glm::dvec3 SampleSunAreaLight(const glm::dvec3& toLight, double angularRadius, const glm::dvec3& n,
                                         const glm::dvec3& v);

    // evaluateIBL, for a surface with this ambient occlusion in an environment of luminance 1 everywhere.
    static glm::dvec3 ShadeUniformEnvironment(const Pixel& pixel, const glm::dvec2& dfg, double NoV, double occlusion);
    static glm::dvec3 ShadeMixtureInUniformEnvironment(const Material& material, const glm::dvec2& dfg, double NoV,
                                                       double occlusion);

    // DFV_Multiscatter, with its samples.
    static glm::dvec2 ComputeDfg(double NoV, double roughness, std::uint32_t sampleCount = 1024);
    // The same integral, as D * V * NoL over the directions of the light, with a regular grid of many more samples.
    static glm::dvec2 IntegrateDfg(double NoV, double roughness);

    static glm::dvec3 PbrNeutral(glm::dvec3 color);
};
