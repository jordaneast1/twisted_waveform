#include "SharedDSP.h"

#include <algorithm>
#include <cmath>

using bdsp::Voice259;

namespace
{
// Both oscillators' coarse knobs cover exactly eight octaves.
const float kOctaves    = 8.f;
const float kHighBaseHz = 27.5f; // .. 7040 Hz
const float kLowBaseHz  = 0.25f; // .. 64 Hz

// Fine tune reach, in octaves either side.
const float kPrinFineOct = 150.f / 1200.f;
const float kModFineOct  = 200.f / 1200.f;

// Octaves per volt of FM with the knob fully up.
const float kFmOctPerVolt = 0.5f;

// Timbre CVs: 5 V sweeps the full range of the knob.
const float kCvPerVolt = 0.2f;

// Volts on an FM jack that sweep the whole of a memory bank.
const float kMemScanVolts = 5.88f;

// How far the coarse knob reaches end to end when tracking, in octaves.
const float kTrackOctaves = 4.f;

// Table positions from here up are the a/b/c memory banks.
const int kFirstMemBank = 5;

int ClampInt(int x, int lo, int hi)
{
    return std::max(lo, std::min(x, hi));
}

float ClampDb(float x)
{
    const float r = shared::SharedDSP::kToneRangeDb;
    return x > r ? r : (x > -r ? x : -r);
}

float OnIf(bool b)
{
    return b ? 1.f : 0.f;
}
} // namespace

namespace shared
{
void SharedDSP::Init(float sample_rate)
{
    voice_.Init(sample_rate);
    eq_.Init(sample_rate);
    ApplyState();
    SetTone(tone_);
}

void SharedDSP::ApplyState()
{
    voice_.SetAaMode((Voice259::AaMode)state_.aa_mode);
    voice_.SetTables(state_.green_table, state_.red_table);
    voice_.SetModShape(state_.shape);
}

void SharedDSP::SetState(const State& s)
{
    state_.green_table = ClampInt(s.green_table, 0, kNumTables - 1);
    state_.red_table   = ClampInt(s.red_table, 0, kNumTables - 1);
    state_.range       = ClampInt(s.range, 0, RANGE_LAST - 1);
    state_.shape       = ClampInt(s.shape, 0, 2);
    state_.mod_type    = ClampInt(s.mod_type, 0, 7);
    state_.aa_mode     = ClampInt(s.aa_mode, 0, 2);
    ApplyState();
}

void SharedDSP::SetAaMode(int mode)
{
    state_.aa_mode = ClampInt(mode, 0, 2);
    voice_.SetAaMode((Voice259::AaMode)state_.aa_mode);
}

void SharedDSP::SetTone(const Tone& t)
{
    tone_.low   = ClampDb(t.low);
    tone_.mid   = ClampDb(t.mid);
    tone_.high  = ClampDb(t.high);
    tone_.level = ClampDb(t.level);
    eq_.Set(tone_.low, tone_.mid, tone_.high, tone_.level);
}

void SharedDSP::Press(Button b)
{
    switch(b)
    {
        case BUTTON_GREEN_TABLE:
            state_.green_table = (state_.green_table + 1) % kNumTables;
            voice_.SetTables(state_.green_table, state_.red_table);
            break;
        case BUTTON_RED_TABLE:
            state_.red_table = (state_.red_table + 1) % kNumTables;
            voice_.SetTables(state_.green_table, state_.red_table);
            break;
        case BUTTON_RANGE: state_.range = (state_.range + 1) % RANGE_LAST; break;
        case BUTTON_SHAPE:
            state_.shape = (state_.shape + 1) % 3;
            voice_.SetModShape(state_.shape);
            break;
        case BUTTON_MOD_TYPE: state_.mod_type = (state_.mod_type + 1) % 8; break;
        default: break;
    }
}

SharedDSP::Outputs SharedDSP::Process(const Controls& c)
{
    // The scan CV is DC-coupled and deliberately unattenuated: the knob is the
    // offset and the jack adds to it.
    voice_.SetMemOffsets(c.mod_fm + c.mod_fm_cv / kMemScanVolts,
                         c.prin_fm + c.prin_fm_cv / kMemScanVolts);

    // --- principal pitch ---------------------------------------------------
    float prin_oct = kOctaves * c.prin_coarse;
    prin_oct += c.prin_fine * kPrinFineOct;
    prin_oct += c.prin_cv * c.prin_cv_amt;
    // The manual never states whether FM is linear, exponential or
    // through-zero. Exponential matches the documented V/oct behaviour of the
    // cv inputs and cannot drive the frequency negative.
    if(!RedIsMemory())
        prin_oct += c.prin_fm_cv * c.prin_fm * kFmOctPerVolt;
    const float prin_hz = kHighBaseHz * std::pow(2.f, prin_oct);

    // --- modulation oscillator pitch ---------------------------------------
    float mod_oct = c.mod_fine * kModFineOct;
    mod_oct += c.mod_cv * c.mod_cv_amt;
    if(!GreenIsMemory())
        mod_oct += c.mod_fm_cv * c.mod_fm * kFmOctPerVolt;

    float mod_hz;
    switch(state_.range)
    {
        case RANGE_HIGH:
            mod_hz = kHighBaseHz
                     * std::pow(2.f, kOctaves * c.mod_coarse + mod_oct);
            break;
        case RANGE_LOW:
            mod_hz
                = kLowBaseHz * std::pow(2.f, kOctaves * c.mod_coarse + mod_oct);
            break;
        case RANGE_TRACK:
        default:
            // Knob centred at unison.
            mod_hz = prin_hz
                     * std::pow(2.f,
                                kTrackOctaves * (c.mod_coarse - 0.5f) + mod_oct);
            break;
    }

    voice_.SetPrincipalFreq(prin_hz);
    voice_.SetModFreq(mod_hz);
    voice_.SetMorph(c.morph + c.morph_cv * kCvPerVolt * c.morph_amt);
    voice_.SetWarp(c.warp + c.warp_cv * kCvPerVolt * c.warp_amt);
    voice_.SetModIndex(c.mod_index
                       + c.mod_index_cv * kCvPerVolt * c.mod_index_amt);
    voice_.SetModRouting(
        state_.mod_type & 1, state_.mod_type & 2, state_.mod_type & 4);

    Outputs out;
    voice_.Process(out.principal, out.mod_audio, out.mod_cv);
    out.principal = eq_.Process(out.principal);
    return out;
}

SharedDSP::Lights SharedDSP::GetLights() const
{
    Lights l;

    // One column of bicolour lamps shared by both banks, so a table selected
    // by both reads orange.
    for(int i = 0; i < kNumTables; i++)
    {
        l.table_green[i] = OnIf(i == state_.green_table);
        l.table_red[i]   = OnIf(i == state_.red_table);
    }

    // Morph balance, including modulation.
    l.morph_red   = voice_.morphResolved();
    l.morph_green = 1.f - l.morph_red;

    l.mod_morph = OnIf(state_.mod_type & 1);
    l.mod_warp  = OnIf(state_.mod_type & 2);
    l.mod_pitch = OnIf(state_.mod_type & 4);

    // Mem skew is entered just by selecting a memory bank.
    l.memskew_green = OnIf(state_.green_table >= kFirstMemBank);
    l.memskew_red   = OnIf(state_.red_table >= kFirstMemBank);

    l.range_track = OnIf(state_.range == RANGE_TRACK);
    l.range_high  = OnIf(state_.range == RANGE_HIGH);
    l.range_low   = OnIf(state_.range == RANGE_LOW);

    l.shape_saw  = OnIf(state_.shape == Voice259::SHAPE_SAW);
    l.shape_rect = OnIf(state_.shape == Voice259::SHAPE_RECT);
    l.shape_tri  = OnIf(state_.shape == Voice259::SHAPE_TRI);

    const float s   = voice_.modSignal();
    l.mod_osc_green = std::max(0.f, s);
    l.mod_osc_red   = std::max(0.f, -s);
    return l;
}

} // namespace shared
