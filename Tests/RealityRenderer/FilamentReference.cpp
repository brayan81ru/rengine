#include "FilamentReference.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{

constexpr double kPi = std::numbers::pi;

double Saturate(double x)
{
    return std::clamp(x, 0.0, 1.0);
}

double Pow5(double x)
{
    return x * x * x * x * x;
}

double GgxDistribution(double roughness, double NoH)
{
    const double a = NoH * roughness;
    const double k = roughness / (1.0 - NoH * NoH + a * a);
    return k * k / kPi;
}

double SmithVisibility(double roughness, double NoV, double NoL)
{
    const double a2 = roughness * roughness;
    const double lambdaV = NoL * std::sqrt((NoV - a2 * NoV) * NoV + a2);
    const double lambdaL = NoV * std::sqrt((NoL - a2 * NoL) * NoL + a2);
    return 0.5 / std::max(lambdaV + lambdaL, 0.0000077);
}

FilamentReference::Material WithMetallic(FilamentReference::Material material, double metallic)
{
    material.metallic = metallic;
    return material;
}

// hemisphereImportanceSampleDggx.
glm::dvec3 SampleMicrofacet(double u, double v, double a)
{
    const double phi = 2.0 * kPi * u;
    const double cosTheta2 = (1.0 - v) / (1.0 + (a + 1.0) * ((a - 1.0) * v));
    const double sinTheta = std::sqrt(std::max(1.0 - cosTheta2, 0.0));
    return {sinTheta * std::cos(phi), sinTheta * std::sin(phi), std::sqrt(cosTheta2)};
}

} // namespace

double FilamentReference::GetRoughness(double perceptualRoughness)
{
    return std::clamp(perceptualRoughness, 0.045, 1.0);
}

FilamentReference::Pixel FilamentReference::GetPixel(const Material& material, double dfgY)
{
    Pixel pixel;
    pixel.diffuseColor = material.baseColor * (1.0 - material.metallic);
    const double dielectricF0 = 0.16 * material.reflectance * material.reflectance;
    pixel.f0 = material.baseColor * material.metallic + dielectricF0 * (1.0 - material.metallic);
    pixel.perceptualRoughness = GetRoughness(material.roughness);
    pixel.roughness = pixel.perceptualRoughness * pixel.perceptualRoughness;
    pixel.energyCompensation = 1.0 + pixel.f0 * (1.0 / dfgY - 1.0);
    return pixel;
}

FilamentReference::Shading FilamentReference::Shade(const Pixel& pixel, const glm::dvec3& n, const glm::dvec3& v,
                                                    const glm::dvec3& l)
{
    const glm::dvec3 h = glm::normalize(v + l);
    const double NoV = std::max(glm::dot(n, v), 1e-4);
    const double NoL = Saturate(glm::dot(n, l));
    const double NoH = Saturate(glm::dot(n, h));
    const double LoH = Saturate(glm::dot(l, h));
    const double f90 = Saturate(glm::dot(pixel.f0, glm::dvec3(50.0 * 0.33)));

    Shading result;
    // k <= 453.5, on every platform.
    result.distribution = std::min(GgxDistribution(pixel.roughness, NoH), 453.5 * 453.5 / kPi);
    result.visibility = SmithVisibility(pixel.roughness, NoV, NoL);
    result.fresnel = pixel.f0 + (f90 - pixel.f0) * Pow5(1.0 - LoH);
    result.specular =
        result.distribution * result.visibility * result.fresnel * pixel.energyCompensation * NoL;
    result.diffuse = pixel.diffuseColor * (NoL / kPi);
    return result;
}

glm::dvec3 FilamentReference::ShadeMixture(const Material& material, double dfgY, const glm::dvec3& n,
                                           const glm::dvec3& v, const glm::dvec3& l)
{
    const Shading dielectric = Shade(GetPixel(WithMetallic(material, 0.0), dfgY), n, v, l);
    const Shading metal = Shade(GetPixel(WithMetallic(material, 1.0), dfgY), n, v, l);
    return glm::mix(dielectric.diffuse + dielectric.specular, metal.diffuse + metal.specular, material.metallic);
}

glm::dvec3 FilamentReference::SampleSunAreaLight(const glm::dvec3& toLight, double angularRadius, const glm::dvec3& n,
                                                 const glm::dvec3& v)
{
    const glm::dvec3 reflected = 2.0 * glm::dot(n, v) * n - v;
    const double LoR = glm::dot(toLight, reflected);
    const double d = std::cos(angularRadius);
    if (LoR >= d)
    {
        return reflected;
    }
    const glm::dvec3 s = glm::normalize(reflected - LoR * toLight);
    return glm::normalize(toLight * d + s * std::sin(angularRadius));
}

glm::dvec3 FilamentReference::ShadeUniformEnvironment(const Pixel& pixel, const glm::dvec2& dfg, double NoV,
                                                      double occlusion)
{
    const glm::dvec3 e = glm::mix(glm::dvec3(dfg.x), glm::dvec3(dfg.y), pixel.f0);
    const double specularOcclusion =
        Saturate(std::pow(NoV + occlusion, std::exp2(-16.0 * pixel.roughness - 1.0)) - 1.0 + occlusion);
    return e * pixel.energyCompensation * specularOcclusion + pixel.diffuseColor * (1.0 - e) * occlusion;
}

glm::dvec3 FilamentReference::ShadeMixtureInUniformEnvironment(const Material& material, const glm::dvec2& dfg,
                                                               double NoV, double occlusion)
{
    const Pixel dielectric = GetPixel(WithMetallic(material, 0.0), dfg.y);
    const Pixel metal = GetPixel(WithMetallic(material, 1.0), dfg.y);
    return glm::mix(ShadeUniformEnvironment(dielectric, dfg, NoV, occlusion),
                    ShadeUniformEnvironment(metal, dfg, NoV, occlusion), material.metallic);
}

glm::dvec2 FilamentReference::ComputeDfg(double NoV, double roughness, std::uint32_t sampleCount)
{
    const glm::dvec3 v(std::sqrt(1.0 - NoV * NoV), 0.0, NoV);
    glm::dvec2 sum(0.0);
    for (std::uint32_t i = 0; i < sampleCount; ++i)
    {
        // hammersley: the radical inverse in base 2.
        double inverse = 0.0;
        double digit = 0.5;
        for (std::uint32_t bits = i; bits != 0; bits >>= 1)
        {
            inverse += (bits & 1u) != 0 ? digit : 0.0;
            digit *= 0.5;
        }
        const glm::dvec3 h = SampleMicrofacet(static_cast<double>(i) / sampleCount, inverse, roughness);
        const glm::dvec3 l = 2.0 * glm::dot(v, h) * h - v;
        const double VoH = Saturate(glm::dot(v, h));
        const double NoL = Saturate(l.z);
        const double NoH = Saturate(h.z);
        if (NoL > 0.0)
        {
            const double value = SmithVisibility(roughness, NoV, NoL) * NoL * (VoH / NoH);
            sum += glm::dvec2(value * Pow5(1.0 - VoH), value);
        }
    }
    return sum * (4.0 / sampleCount);
}

glm::dvec2 FilamentReference::IntegrateDfg(double NoV, double roughness)
{
    constexpr int kAngles = 128; // Over half a turn: the other half is symmetric.
    constexpr int kRadii = 1024;
    const glm::dvec3 v(std::sqrt(1.0 - NoV * NoV), 0.0, NoV);
    glm::dvec2 sum(0.0);
    for (int angle = 0; angle < kAngles; ++angle)
    {
        for (int radius = 0; radius < kRadii; ++radius)
        {
            // Smoothly denser towards both ends, where the integrand changes the most. weight: the derivative.
            const double t = (radius + 0.5) / kRadii;
            const double y = t * t * (3.0 - 2.0 * t);
            const double weight = 6.0 * t * (1.0 - t);
            const glm::dvec3 h = SampleMicrofacet(0.5 * (angle + 0.5) / kAngles, y, roughness);
            const double VoH = glm::dot(v, h);
            const glm::dvec3 l = 2.0 * VoH * h - v;
            if (VoH <= 0.0 || l.z <= 0.0)
            {
                continue;
            }
            const double distribution = GgxDistribution(roughness, h.z);
            const double density = distribution * h.z / (4.0 * VoH); // Of l, in 1/sr.
            const double value =
                distribution * SmithVisibility(roughness, NoV, l.z) * l.z * weight / density;
            sum += glm::dvec2(value * Pow5(1.0 - VoH), value);
        }
    }
    return sum / static_cast<double>(kAngles * kRadii);
}

glm::dvec3 FilamentReference::PbrNeutral(glm::dvec3 color)
{
    constexpr double kStartCompression = 0.8 - 0.04;
    constexpr double kDesaturation = 0.15;
    const double x = std::min({color.r, color.g, color.b});
    const double offset = x < 0.08 ? x - 6.25 * x * x : 0.04;
    color -= offset;
    const double peak = std::max({color.r, color.g, color.b});
    if (peak < kStartCompression)
    {
        return color;
    }
    constexpr double d = 1.0 - kStartCompression;
    const double newPeak = 1.0 - d * d / (peak + d - kStartCompression);
    color *= newPeak / peak;
    const double g = 1.0 - 1.0 / (kDesaturation * (peak - newPeak) + 1.0);
    return glm::mix(color, glm::dvec3(newPeak), g);
}
