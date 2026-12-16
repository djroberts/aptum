#pragma once

#include <array>

namespace aptum
{

/** Oscillator character models (choice parameter order - append only, indices are saved in state). */
enum AnalogModel : int
{
    ModelIdeal = 0,   // textbook band-limited shapes
    ModelMiniD,       // Moog Model D-style discrete ramp core
    ModelCurtis,      // Curtis CEM3340-style chip VCO (Prophet-5 rev3 era)
    ModelSSM,         // SSM2030-style chip VCO (Prophet-5 rev2 era)
    ModelSEM,         // Oberheim SEM-style discrete VCO
    ModelJuno,        // Roland Juno-style DCO
    NumModels
};

/**
    Physical-ish description of an oscillator's waveform character.

    Time-based effects (reset/flyback time, spike decay) are given in microseconds and
    filters in Hz, so the resulting *shape depends on the note frequency* - exactly like
    the hardware. Tables are rendered per frequency band from these numbers.

    No public measurements exist for most of these chips; values are informed estimates
    (see CLAUDE.md "Analog models") and are meant to be tuned by ear.
*/
struct ShapeModel
{
    const char* name;
    float rampCurve;    // exponential-charge curvature of the saw ramp at refHz (0 = linear)
    float curveTrack;   // curvature scales with (refHz / f)^curveTrack (0 = constant, e.g. DCO)
    float resetUs;      // saw flyback (capacitor discharge) time
    float spike;        // overshoot below the floor right after reset (fraction of full scale)
    float spikeUs;      // decay time of that overshoot
    float triSkew;      // triangle rise/fall asymmetry (-0.2 .. 0.2)
    float triRound;     // triangle peak rounding, static (0 .. 1)
    float triNotch;     // depth of the reset glitch at the triangle peak (saw-core chips); width = resetUs
    float triSlewUs;    // shaper slew: peaks rounded over this time, so rounding grows with pitch
    float sineShape;    // 0 = ideal tri->sine shaper, 1 = diff-pair tanh shaper (more THD)
    float drive;        // output stage soft saturation (0 = none)
    float couplingHz;   // AC-coupling high-pass: droop / tilt (0 = DC coupled)
    float bufferLpHz;   // output buffer low-pass: edge rounding (0 = none)
};

inline constexpr float modelRefHz = 110.0f;

inline constexpr std::array<ShapeModel, NumModels> shapeModels {{
    //  name           curve  track  resetUs spike  spikeUs triSkew triRound notch  slewUs sineShp drive  coupHz  lpHz
    { "Ideal",         0.0f,  0.0f,  0.0f,   0.0f,  0.0f,   0.0f,   0.0f,    0.0f,  0.0f,  0.0f,   0.0f,  0.0f,   0.0f     },
    { "Mini D",        0.9f,  0.5f,  6.0f,   0.0f,  0.0f,   0.03f,  0.35f,   0.25f, 25.0f, 0.7f,   0.35f, 8.0f,   14000.0f },
    { "Curtis 3340",   0.08f, 0.5f,  2.5f,   0.10f, 4.0f,   0.0f,   0.08f,   0.35f, 6.0f,  0.25f,  0.0f,  4.0f,   28000.0f },
    { "SSM 2030",      0.2f,  0.5f,  4.0f,   0.04f, 6.0f,   0.01f,  0.18f,   0.3f,  12.0f, 0.45f,  0.2f,  6.0f,   18000.0f },
    { "OB SEM",        0.4f,  0.5f,  8.0f,   0.0f,  0.0f,  -0.02f,  0.22f,   0.15f, 20.0f, 0.5f,   0.25f, 12.0f,  12000.0f },
    { "Juno DCO",      0.3f,  0.0f,  1.5f,   0.05f, 2.0f,   0.0f,   0.05f,   0.1f,  6.0f,  0.3f,   0.0f,  12.0f,  20000.0f },
}};

} // namespace aptum
