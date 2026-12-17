#pragma once

#include <array>

namespace aptum
{

inline constexpr int numOscs = 3;   // identical oscillators; subs belong to osc 1

/** Glide time for every per-sample-smoothed control (levels, widths, phases, pans, filter knobs, drive).
    Long enough that a full-range jump can't click (0.8 / 144 samples per step at 48 kHz),
    short enough that modulation keeps its speed: with matrix updates every 32 samples it
    behaves like a ~50 Hz lowpass, so even a 20 Hz LFO keeps most of its depth. */
inline constexpr double paramSmoothingSeconds = 0.003;

inline constexpr int numEnvs = 4;

/** Where an oscillator / sub / noise goes: one of the three filters, or straight to the voice output
    (choice parameter order - append only, indices are saved in state). */
enum SourceOutput : int { OutFilter1 = 0, OutFilter2, OutFilter3, OutDirect, NumSourceOutputs };

/** Waveform slots of Osc 1, in UI order. */
enum Wave : int { WaveSaw = 0, WavePulse, WaveSine, WaveTri, NumWaves };

/** Plain snapshot of parameter values, refreshed once per audio block
    on the audio thread and read by every voice. */
struct Osc1Settings
{
    std::array<bool, NumWaves>  waveOn    { true, false, false, false };
    std::array<float, NumWaves> waveLevel { 0.8f, 0.8f, 0.8f, 0.8f };
    std::array<float, NumWaves> wavePhase { 0.0f, 0.0f, 0.0f, 0.0f };  // offset 0..1 vs. accumulator
    float pulseWidth   = 0.5f;   // duty cycle 0..1
    int   unison       = 1;      // 1..7
    float detuneCents  = 18.0f;  // outer-voice detune
    float spread       = 0.6f;   // stereo spread 0..1
    float pan          = 0.0f;   // -1..1, offsets the whole unison stack (voice pan = pan + pos*spread, clamped)
    float pitchSemis   = 0.0f;   // octave*12 + semi + fine/100
    float level        = 0.8f;
    int   model        = 0;      // AnalogModel
    float drift        = 0.0f;   // 0..1 analog pitch drift / tolerance
    int   ampEnv       = 0;      // envelope index 0..numEnvs-1
    int   output       = OutFilter1;   // SourceOutput
};

/** Sub oscillator waveforms (choice parameter order - append only, indices are saved in state). */
enum SubWave : int { SubSine = 0, SubTri, SubPulse, SubSaw, NumSubWaves };

/** Sub oscillator: locked to the Osc 1 base accumulator, -3..+3 octaves (positive = down). */
struct SubSettings
{
    bool  on    = false;
    int   wave  = SubPulse;
    float level = 0.8f;
    float phase = 0.0f;   // offset 0..1 of the *sub's own* cycle
    float width = 0.5f;   // pulse duty cycle
    int   model = 0;      // AnalogModel
    int   ampEnv = 0;     // envelope index 0..numEnvs-1
    float pan   = 0.0f;   // -1..1
    int   octave = 1;     // octaves below Osc 1: -3..3 (param value is the negative; negative = above)
    int   output = OutFilter1;   // SourceOutput
};

inline constexpr int numSubs = 2;
inline constexpr int numNoises = 2;   // sub 1 defaults to -1 octave, sub 2 to -2

/** Noise colours (choice parameter order - append only, indices are saved in state). */
enum NoiseType : int { NoiseWhite = 0, NoisePink, NoiseArcade, NumNoiseTypes };

/** Per-voice noise generator, mixed in before the filters. */
struct NoiseSettings
{
    bool  on     = false;
    int   type   = NoiseWhite;
    float level  = 0.5f;
    float tone   = 0.0f;   // -1 (dark) .. 0 (flat) .. +1 (bright)
    float pan    = 0.0f;   // -1..1
    float keyTrack = 0.0f; // 0..1: how much the noise rate follows the played note
    float rate   = 0.0f;   // semitones, shifts the noise rate (-48..48)
    int   ampEnv = 0;      // envelope index 0..numEnvs-1
    int   output = OutFilter1;   // SourceOutput
};

struct EnvSettings
{
    float attack  = 0.004f;  // seconds
    float decay   = 0.35f;
    float sustain = 0.75f;   // 0..1
    float release = 0.28f;
    float attackCurve  = 0.0f;   // -1..1, 0 = straight (see envCurve)
    float decayCurve   = 0.0f;
    float releaseCurve = 0.0f;
    float volume       = 1.0f;   // 0..1 gain on what this envelope drives (sources read the bare shape)
};

/** Filter types (choice parameter order - append only, indices are saved in state). */
enum FilterType : int
{
    FilterJunoLp = 0,   // Juno IR3109 4-pole ladder, resonant to self-oscillation
    FilterJunoHp,       // Juno 1-pole HPF (continuous) + resonance bump
    FilterLp12, FilterLp18, FilterLp24,
    FilterBp12, FilterBp18, FilterBp24,
    FilterHp12, FilterHp18, FilterHp24,
    FilterJp4Lp,        // Jupiter-4 OTA 4-pole ladder, gritty, screams into self-oscillation
    FilterJp6Lp,        // Jupiter-6: two resonant 2-pole SVF sections (IR3109), LP+LP
    FilterJp6Bp,        //   LP section into HP section
    FilterJp6Hp,        //   HP+HP
    FilterJp8Lp12,      // Jupiter-8 IR3109 ladder, output from pole 2 (feedback still from pole 4)
    FilterJp8Lp24,      // Jupiter-8 IR3109 ladder, output from pole 4; resonance stops short of oscillation
    FilterSemLp,        // Oberheim SEM: 2-pole OTA state-variable, resonance = less damping (never oscillates)
    FilterSemBp,
    FilterSemNotch,     //   LP + HP (the mode knob's centre)
    FilterSemHp,
    FilterMs20Lp,       // Korg MS-20 (Korg35): 2-pole Sallen-Key, diode-clipped feedback, screams into oscillation
    FilterMs20Hp,       //   the matching high-pass (same loop, mirrored one-poles)
    FilterMoogLp24,     // Moog transistor ladder, Newton-solved ZDF, self-oscillates at full resonance
    FilterMoogLp12,     //   output from pole 2 (feedback still from pole 4)
    FilterMoogBp,       //   pole mix: 2-pole HP x 2-pole LP
    FilterMoogHp,       //   pole mix: 4-pole HP
    FilterSteinerLp,    // Steiner-Parker Synthacon: 12 dB diode-bridge multimode, diode-clipped feedback, screams
    FilterSteinerBp,    //   same core, band-pass node
    FilterSteinerHp,    //   same core, high-pass node
    FilterDisperser,    // Misc: cascade of first-order all-passes (cutoff = corner, res = feedback)
    FilterCombPos,      // Misc: feedback comb, pitch = cutoff, res = feedback (positive)
    FilterCombNeg,      //   feedback comb, inverted feedback (hollow, odd harmonics)
    FilterCombFf,       //   feed-forward comb (notches), res = depth
    FilterDistComb,     //   feedback comb with a damped tanh in the loop (res = feedback / drive)
    FilterNotch,        //   12 dB band-reject, res = narrower
    FilterDualBp,       //   two band-passes an octave apart around the cutoff
    FilterDualNotch,    //   two notches an octave apart around the cutoff
    FilterFormantA,     //   two-band vowel formant filter "ah"; cutoff shifts the formants (1 kHz = natural)
    FilterFormantI,     //   vowel "ee"
    FilterFormantU,     //   vowel "oo"
    FilterSampleHold,   //   sample-and-hold decimator, cutoff = hold rate
    NumFilterTypes
};

inline constexpr int numFilters = 3;

/** Filter 1 feeds filters 2 and 3, which run one after the other or side by side. */
enum FilterRouting : int { RoutingSerial = 0, RoutingParallel, NumRoutings };

struct FilterSettings
{
    bool  on       = false;
    int   type     = FilterJunoLp;
    float cutoff   = 20000.0f;   // Hz
    float res      = 0.0f;       // 0..1
    float drive    = 0.0f;       // 0..1
    float keyTrack = 0.0f;       // 0..1 (1 = cutoff follows the keyboard 1:1)
    float volume   = 1.0f;       // linear output gain
    float pan      = 0.0f;       // -1..1 stereo balance of the filter output
    int   poles    = 48;         // 1..100 all-pass stages (Disperser only, not modulatable)
};

//==============================================================================
// LFOs

inline constexpr int numLfos = 4;

/** Choice parameter orders - append only, indices are saved in state. */
enum LfoShape : int { LfoSine = 0, LfoTriangle, LfoSawUp, LfoSawDown, LfoSquare, LfoSampleHold, LfoSmoothRandom, NumLfoShapes };
enum LfoTrigger : int { LfoFree = 0, LfoRetrigger, LfoOneShot, NumLfoTriggers };

struct LfoSettings
{
    int   shape    = LfoSine;
    float rateHz   = 2.0f;
    bool  sync     = false;
    int   division = 0;          // index into lfoDivisions (see Lfo.h)
    int   trigger  = LfoRetrigger;
    bool  mono     = false;      // true: one LFO shared by all voices; false: one per voice
    float phase    = 0.0f;       // 0..1 start / offset phase
    float delay    = 0.0f;       // seconds before the LFO starts after a trigger
    float fade     = 0.0f;       // seconds to fade in after the delay
    float smooth   = 0.0f;       // 0..1 output slew (rounds squares and S&H steps)
    float volume   = 1.0f;       // 0..1 output gain
};

//==============================================================================
// Modulation matrix

inline constexpr int numModSlots = 16;
inline constexpr int numMacros = 4;

/** Choice parameter order - append only. */
enum ModSource : int
{
    SrcNone = 0,
    SrcEnv1, SrcEnv2, SrcEnv3, SrcEnv4,
    SrcLfo1, SrcLfo2, SrcLfo3, SrcLfo4,
    SrcVelocity, SrcNote, SrcModWheel, SrcAftertouch, SrcPitchBend, SrcRandom,
    SrcMacro1, SrcMacro2, SrcMacro3, SrcMacro4,
    NumModSources
};

struct ModRoute
{
    int   source  = SrcNone;
    int   dest    = -1;          // index into modDestinations(), -1 = none
    float amount  = 0.0f;        // -1..1 = -/+100 % of the destination knob's range
    bool  bipolar = false;       // source swings -1..1 (true) or 0..1 (false)
    bool  enabled = true;        // slot switched on in the matrix
};

/** Per-block info from the host / processor that voices need. */
struct BlockInfo
{
    double bpm = 120.0;
    std::array<const float*, numLfos> monoLfo {};   // per-sample values of mono LFOs for this block
    std::array<double, numLfos> freePhase {};       // free-running LFO clocks at block start
    std::array<double, numLfos> rateHz {};          // effective rate (sync resolved)
    float modWheel = 0.0f;                          // 0..1
    std::array<float, numMacros> macros {};         // macro knobs 0..1
    float bendUp = 2.0f, bendDown = 2.0f;           // pitch wheel range in semitones
    float pressure = 0.0f;                          // channel aftertouch 0..1
};

/** Voice allocation (choice parameter order - append only, indices are saved in state).
    Mono: one voice, overlapping notes glide without retriggering; separate notes retrigger. Legato: polyphonic, but notes played while
    others are held join their envelope / LFO position instead of retriggering. */
enum VoiceMode : int { VoicePoly = 0, VoiceMono, VoiceLegato, NumVoiceModes };

struct VoicingSettings
{
    int   mode         = VoicePoly;
    float glideSeconds = 0.0f;    // portamento time, 0 = off
    bool  glideAlways  = false;   // glide from the previous note even when notes don't overlap
};

/** Osc 3 -> Osc 2 link (Jupiter-8 style). Osc 3's base clock is the master: it hard-syncs every
    Osc 2 unison voice, and its waveform (pre level / envelope) drives Osc 2's pitch exponentially,
    like the Jupiter-8's VCO-2 -> VCO-1 cross mod. While linked, Osc 2 and 3 run 8x oversampled. */
struct OscLinkSettings
{
    bool  sync = false;
    float xmod = 0.0f;   // 0..1 cross-mod depth
};

struct SynthSettings
{
    std::array<Osc1Settings, numOscs> osc;
    OscLinkSettings link;
    std::array<SubSettings, numSubs> subs;   // locked to osc[0]
    std::array<NoiseSettings, numNoises> noises;
    VoicingSettings voicing;
    std::array<EnvSettings, numEnvs> envs;
    std::array<FilterSettings, numFilters> filters;
    int filterRouting = RoutingSerial;
    std::array<LfoSettings, numLfos> lfos;
    std::array<ModRoute, numModSlots> mods;
    BlockInfo block;
};

} // namespace aptum
