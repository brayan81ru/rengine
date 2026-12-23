#pragma once

namespace reality::renderer
{

// The CVars of the bias in a frame, already limited to their ranges. For all the lights. The unit is the texel of the map
// that is read, so they are right for any resolution and cascade.
//
// Everything is applied to the point that receives the shadow, and the maps keep the exact depth: PCSS needs it to
// measure distances, a change of these CVars does not draw the maps again, and there are no more pipelines. Besides,
// NVRHI ignores RasterState::slopeScaledDepthBias when depthBias is 0.
// - r.Shadows.Bias.Depth: towards the light. Defaults to 0.5, limited to [0, 8].
// - r.Shadows.Bias.Slope: towards the light, times the tangent of the angle between the normal and the light. Defaults to
//   0, limited to [0, 8]: the plane of the surface already corrects the slope, and this only lets more light through the
//   corners.
// - r.Shadows.Bias.Normal: along the geometric normal, times the sine of that angle. Defaults to 0.5, limited to [0, 8].
// - r.Shadows.Bias.MaxSlope: the largest tangent, for the slope bias and for the plane of the surface. Defaults to 20,
//   which is the one at GrazingCosine, limited to [1, 64]. With less, planes shade themselves beyond that angle.
// - r.Shadows.Bias.GrazingCosine: the shadow is complete where the light is behind the triangle, and fades in from there to
//   this cosine, because at that angle a map cannot tell. Defaults to 0.05, limited to [0.001, 0.5].
//
// The first and the third add up to at least half a texel along the normal at any angle: what r.Shadows.CSM.MaxErrorTexels
// lets the mesh of the map be out of its place. The level of detail of the image is ShadowConstants::receiverError. The
// tests of docs/architecture/shadows.md check them; the Ticket 9.6 does it again with its filters.
//
// Sources: Isidoro, "Shadow Mapping: GPU-based Tips and Techniques", GDC 2006, for the plane of the receiver; Holbert,
// "Saying Goodbye to Shadow Acne", GDC 2011, for the offset along the normal.
struct ShadowBiasSettings
{
    float depth = 0.5f;
    float slope = 0.0f;
    float normal = 0.5f;
    float maxSlope = 20.0f;
    float grazingCosine = 0.05f;

    static ShadowBiasSettings FromCVars();
};

} // namespace reality::renderer
