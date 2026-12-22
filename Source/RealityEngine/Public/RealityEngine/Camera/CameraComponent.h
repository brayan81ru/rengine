#pragma once

namespace reality::engine
{

// A physical camera. It is where its entity is and looks along its -Z, with +Y up; the scale is ignored.
//
// The defaults of the exposure are those of Filament: f/16, 1/125 s and ISO 100, for a sunny day (EV100 14.97).
// Values out of range are clamped by CameraOptics, which is who interprets them; here they stay as written.
//
// Plain data: change it freely. Threads: see World.
struct CameraComponent
{
    // Exposure.
    float m_aperture = 16.0f; // f-stops.
    float m_shutterSpeed = 1.0f / 125.0f; // Seconds.
    float m_sensitivity = 100.0f; // ISO.

    // Lens. Both decide the vertical field of view; the horizontal one follows the shape of the image. Filament
    // has a fixed sensor of 24 mm: with another one, the same focal length gives another field of view.
    float m_focalLength = 28.0f; // Millimeters.
    float m_sensorHeight = 24.0f; // Millimeters.

    float m_focusDistance = 10.0f; // Meters, along the view direction. Only for the depth of field.

    // Meters. There is no far plane: the projection is infinite.
    float m_nearPlane = 0.1f;
};

} // namespace reality::engine
