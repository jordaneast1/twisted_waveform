#pragma once

#include <cstdint>

#include "SharedDSP.h"

/** Plays the whole instrument from one knob and one button.
 *
 *  The button steps through pages, and the knob sets that page's parameter.
 *  Holding the button instead steps the mode belonging to that page, and keeps
 *  stepping while held:
 *
 *    page  knob               hold
 *    1     principal pitch
 *    2     morph              next red table
 *    3     warp               next green table
 *    4     modulation pitch   next range (track, high, low)
 *    5     modulation index   next destination (morph, warp, pitch, in any mix)
 *    6     modulation FM      next modulation shape (saw, rect, triangle)
 *    7     principal FM
 *
 *  On pages 6 and 7 the knob scans program memory once green (page 6) or red
 *  (page 7) is on a memory bank.
 *
 *  The LED blinks the page number. After changing page the knob does nothing
 *  until it passes the parameter's current value, so values don't jump.
 *
 *  No daisy headers in here, so it can be tested on a computer.
 */
class BreadboardUi
{
  public:
    static const int kNumPages = 7;

    void Update(uint32_t                     now_ms,
                float                        knob,
                bool                         pressed,
                shared::SharedDSP&           dsp,
                shared::SharedDSP::Controls& c)
    {
        if(!started_)
        {
            // Let the ADC settle, then start from wherever the knob is
            // rather than waiting for it to be moved.
            if(start_ms_ == 0)
                start_ms_ = now_ms + 1;
            if(now_ms < start_ms_ + kStartupMs)
                return;
            knob_    = knob;
            caught_  = true;
            started_ = true;
        }

        UpdateButton(now_ms, pressed, dsp);

        // Smoothing, or ADC noise turns into audible pitch noise.
        const float before = knob_;
        knob_ += kSmoothing * (knob - knob_);

        float& value = PageValue(c);
        if(!caught_)
        {
            const bool near    = Abs(knob_ - value) < kCatchWindow;
            const bool crossed = (before - value) * (knob_ - value) <= 0.f;
            caught_            = near || crossed;
        }
        if(caught_)
            value = knob_;
    }

    /** Blinks page + 1 times, then pauses. */
    bool Led(uint32_t now_ms) const
    {
        const uint32_t pages = (uint32_t)page_ + 1;
        const uint32_t t     = now_ms % (pages * kBlinkMs + kPauseMs);
        return t < pages * kBlinkMs && t % kBlinkMs < kBlinkMs / 2;
    }

    int Page() const { return page_; }

  private:
    void UpdateButton(uint32_t now_ms, bool pressed, shared::SharedDSP& dsp)
    {
        if(pressed && !was_pressed_)
        {
            step_at_ms_ = now_ms + kHoldMs;
            held_       = false;
        }
        else if(pressed && (int32_t)(now_ms - step_at_ms_) >= 0)
        {
            step_at_ms_ = now_ms + kHoldMs;
            held_       = true;
            PressPageButton(dsp);
        }
        else if(!pressed && was_pressed_ && !held_)
        {
            page_   = (page_ + 1) % kNumPages;
            caught_ = false;
        }
        was_pressed_ = pressed;
    }

    float& PageValue(shared::SharedDSP::Controls& c) const
    {
        switch(page_)
        {
            case 1: return c.morph;
            case 2: return c.warp;
            case 3: return c.mod_coarse;
            case 4: return c.mod_index;
            case 5: return c.mod_fm;
            case 6: return c.prin_fm;
            default: return c.prin_coarse;
        }
    }

    void PressPageButton(shared::SharedDSP& dsp) const
    {
        using shared::SharedDSP;
        switch(page_)
        {
            case 1: dsp.Press(SharedDSP::BUTTON_RED_TABLE); break;
            case 2: dsp.Press(SharedDSP::BUTTON_GREEN_TABLE); break;
            case 3: dsp.Press(SharedDSP::BUTTON_RANGE); break;
            case 4: dsp.Press(SharedDSP::BUTTON_MOD_TYPE); break;
            case 5: dsp.Press(SharedDSP::BUTTON_SHAPE); break;
            default: break;
        }
    }

    static float Abs(float x) { return x < 0.f ? -x : x; }

    static constexpr uint32_t kStartupMs   = 50;
    static constexpr uint32_t kHoldMs      = 600;
    static constexpr uint32_t kBlinkMs     = 250;
    static constexpr uint32_t kPauseMs     = 900;
    static constexpr float    kCatchWindow = 0.015f;
    static constexpr float    kSmoothing   = 0.005f; // per audio block

    int      page_        = 0;
    float    knob_        = 0.f;
    bool     caught_      = false;
    bool     started_     = false;
    bool     was_pressed_ = false;
    bool     held_        = false;
    uint32_t start_ms_    = 0;
    uint32_t step_at_ms_  = 0;
};
