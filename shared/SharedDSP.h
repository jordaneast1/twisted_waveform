#pragma once

#include "dsp/Eq.h"
#include "dsp/Voice259.h"

namespace shared
{
/** The Twist instrument, shared by the Daisy firmware and the VCV Rack module.
 *
 *  Everything that affects how it sounds or behaves is in here: the voice, the
 *  knob and CV laws, what each button does, and which lamps are lit. A host
 *  only moves values between its own hardware and the structs below.
 *
 *  Units are the same on both hosts:
 *    - knobs are 0..1, and bipolar knobs -1..1
 *    - jacks are in volts, with 1 V/oct pitch
 *    - outputs are normalised, and the host scales them to its own levels
 *
 *  No rack.hpp and no daisy_seed.h in this directory.
 */
class SharedDSP
{
  public:
    /** Everything the player can move or patch. The defaults are the panel's
        initial positions, so a host may leave out controls it doesn't have. */
    struct Controls
    {
        // Knobs, 0..1
        float prin_coarse = 0.5f;
        float prin_fm     = 0.f; /**< also scans the RED memory bank */
        float morph       = 0.f;
        float warp        = 0.f;
        float mod_coarse  = 0.5f;
        float mod_fm      = 0.f; /**< also scans the GREEN memory bank */
        float mod_index   = 0.f;

        // Knobs, -1..1
        float prin_fine     = 0.f;
        float prin_cv_amt   = 1.f; /**< full, so the jack is 1 V/oct */
        float morph_amt     = 0.f;
        float warp_amt      = 0.f;
        float mod_fine      = 0.f;
        float mod_cv_amt    = 1.f;
        float mod_index_amt = 0.f;

        // Jacks, in volts
        float prin_cv      = 0.f;
        float prin_fm_cv   = 0.f;
        float morph_cv     = 0.f;
        float warp_cv      = 0.f;
        float mod_cv       = 0.f;
        float mod_fm_cv    = 0.f;
        float mod_index_cv = 0.f;
    };

    struct Outputs
    {
        float principal; /**< about -1..1 */
        float mod_audio; /**< about -1..1 */
        float mod_cv;    /**< 0..1 */
    };

    /** The momentary buttons, each of which steps a latched mode. */
    enum Button
    {
        BUTTON_GREEN_TABLE,
        BUTTON_RED_TABLE,
        BUTTON_RANGE,
        BUTTON_SHAPE,
        BUTTON_MOD_TYPE,
        BUTTON_LAST
    };

    enum Range
    {
        RANGE_TRACK, /**< follows the principal oscillator */
        RANGE_HIGH,  /**< 27.5 Hz .. 7040 Hz */
        RANGE_LOW,   /**< 0.25 Hz .. 64 Hz */
        RANGE_LAST
    };

    /** The latched modes. Hosts save and restore this; nothing else in the
        instrument needs to survive a power cycle. */
    struct State
    {
        int green_table = 0; /**< 0..7: tables 1-5, then a, b, c */
        int red_table   = 1;
        int range       = RANGE_LOW;
        int shape       = bdsp::Voice259::SHAPE_TRI;
        int mod_type    = 0; /**< bit 0 morph, bit 1 warp, bit 2 pitch */
        int aa_mode     = bdsp::Voice259::AA_OFF;

        bool operator!=(const State& o) const
        {
            return green_table != o.green_table || red_table != o.red_table
                   || range != o.range || shape != o.shape
                   || mod_type != o.mod_type || aa_mode != o.aa_mode;
        }
    };

    /** Tone controls for the principal output, all in dB. */
    struct Tone
    {
        float low   = 0.f; /**< shelf below 120 Hz */
        float mid   = 0.f; /**< around 800 Hz */
        float high  = 0.f; /**< shelf above 5 kHz */
        float level = 0.f;

        bool operator!=(const Tone& o) const
        {
            return low != o.low || mid != o.mid || high != o.high
                   || level != o.level;
        }
    };

    /** How far a Tone control goes either way. */
    static constexpr float kToneRangeDb = 12.f;

    static constexpr int kNumTables = 8;

    /** Lamp brightnesses, 0..1. */
    struct Lights
    {
        float table_green[kNumTables], table_red[kNumTables];
        float morph_green, morph_red;
        float mod_morph, mod_warp, mod_pitch;
        float memskew_green, memskew_red;
        float range_track, range_high, range_low;
        float shape_saw, shape_rect, shape_tri;
        float mod_osc_green, mod_osc_red; /**< oscillator above / below zero */
    };

    /** Call before Process(), and again whenever the sample rate changes.
        Keeps the current State and Tone. */
    void Init(float sample_rate);

    /** Advance by one sample. */
    Outputs Process(const Controls& c);

    /** Call once each time a button goes down. Cheap enough for the audio
        callback. */
    void Press(Button b);

    const State& GetState() const { return state_; }

    /** Restores saved modes. Out-of-range values are clamped, so it is safe to
        pass whatever came off disk or out of flash. */
    void SetState(const State& s);

    /** \param mode a bdsp::Voice259::AaMode */
    void SetAaMode(int mode);

    const Tone& GetTone() const { return tone_; }

    /** Values beyond kToneRangeDb are clamped. Not meant for every sample. */
    void SetTone(const Tone& t);

    Lights GetLights() const;

    /** While a memory bank is selected, that side's FM knob and jack scan it
        instead of doing FM. The wiring crosses over: the modulation
        oscillator's FM controls scan green, the principal's scan red. */
    bool GreenIsMemory() const { return voice_.greenIsMemory(); }
    bool RedIsMemory() const { return voice_.redIsMemory(); }

  private:
    void ApplyState();

    bdsp::Voice259 voice_;
    bdsp::Eq       eq_;
    State          state_;
    Tone           tone_;
};

} // namespace shared
