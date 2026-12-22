#pragma once

#include <atomic>
#include <cmath>
#include <cstdint>

namespace eurorack
{
/** Captures the output for the OLED's oscilloscope.
 *
 *  The audio thread calls Process() and the display thread calls Read(). Each
 *  sweep starts on a rising zero crossing and spans about two cycles, or
 *  whatever 100 ms holds if the signal never crosses zero. */
class Scope
{
  public:
    static constexpr int kColumns = 64;

    /** The lowest and highest sample behind each column, about -1..1. */
    struct Frame
    {
        float lo[kColumns];
        float hi[kColumns];
    };

    void Init(float sample_rate)
    {
        window_ = (uint32_t)(sample_rate * 0.1f);
        clock_ = crossings_ = first_ = last_ = 0;
        step_                                = 1;
        armed_                               = false;
        column_                              = -1;
        waited_                              = 0;
        ready_.store(false, std::memory_order_release);
    }

    void Process(float x)
    {
        // It has to dip clearly below zero before the next crossing counts.
        bool rising = false;
        if(x < -0.02f)
            armed_ = true;
        else if(armed_ && x >= 0.f)
        {
            armed_ = false;
            rising = true;
        }
        UpdateTimebase(rising);

        if(column_ < 0)
        {
            // Hold the last sweep until the display has taken it.
            if(ready_.load(std::memory_order_acquire))
                return;
            if(!rising && ++waited_ < window_)
                return;
            waited_     = 0;
            column_     = 0;
            filled_     = 0;
            sweep_step_ = step_;
        }

        float& lo = frame_.lo[column_];
        float& hi = frame_.hi[column_];
        if(filled_ == 0)
            lo = hi = x;
        lo = x < lo ? x : lo;
        hi = x > hi ? x : hi;
        if(++filled_ < sweep_step_)
            return;
        filled_ = 0;
        if(++column_ == kColumns)
        {
            column_ = -1;
            ready_.store(true, std::memory_order_release);
        }
    }

    /** Copies out the latest sweep. Returns false, leaving out alone, if there
        hasn't been a new one since last time. */
    bool Read(Frame& out)
    {
        if(!ready_.load(std::memory_order_acquire))
            return false;
        out = frame_;
        ready_.store(false, std::memory_order_release);
        return true;
    }

  private:
    void UpdateTimebase(bool rising)
    {
        if(rising)
        {
            if(crossings_++ == 0)
                first_ = clock_;
            last_ = clock_;
        }
        if(++clock_ < window_)
            return;

        const float period = crossings_ > 1
                                 ? (float)(last_ - first_) / (crossings_ - 1)
                                 : 0.5f * window_;
        const float wanted = 2.f * period / kColumns;
        // Ignore small changes, so that modulation doesn't make it zoom about.
        if(std::fabs(wanted - step_) > 0.2f * step_)
            step_ = wanted < 1.f ? 1 : (uint32_t)(wanted + 0.5f);
        clock_ = crossings_ = 0;
    }

    Frame             frame_;
    std::atomic<bool> ready_{false};
    uint32_t window_ = 4800, clock_ = 0, crossings_ = 0, first_ = 0, last_ = 0;
    uint32_t step_ = 1, sweep_step_ = 1, filled_ = 0, waited_ = 0;
    int      column_ = -1;
    bool     armed_  = false;
};

} // namespace eurorack
