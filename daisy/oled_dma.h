#pragma once

#include <cstring>

#include "dev/oled_ssd130x.h"
#include "hid/disp/display.h"

/** A 128x64 SSD1306 on I2C1 that is refreshed in the background.
 *
 *  libDaisy's own driver sends one byte per transaction and waits for each,
 *  which would hold up the main loop, and the LEDs it dims, for about 70 ms a
 *  frame. This sends the whole frame in one DMA transfer instead. */
class OledDma : public daisy::OneBitGraphicsDisplayImpl<OledDma>
{
  public:
    /** Look for the display and set it up. Returns false if it doesn't answer.
     *  Blocks for a few milliseconds. */
    bool Connect()
    {
        using namespace daisy;
        SSD130xI2c128x64Driver::Config cfg;
        I2CHandle::Config& i2c_config = cfg.transport_config.i2c_config;
        i2c_config.speed              = I2CHandle::Config::Speed::I2C_400KHZ;
        i2c_.Init(i2c_config);

        // Its address is one of these, depending on its address jumper.
        for(uint8_t address : {0x3C, 0x3D})
        {
            uint8_t display_off[2] = {0x00, 0xAE};
            if(i2c_.TransmitBlocking(address, display_off, 2, 10)
               != I2CHandle::Result::OK)
                continue;

            address_                         = address;
            cfg.transport_config.i2c_address = address;
            SSD130xI2c128x64Driver driver;
            driver.Init(cfg);

            // Turn the picture half way round, to suit how the OLED is mounted:
            // scan the columns and the rows the opposite way to libDaisy.
            uint8_t half_turn[] = {0x00, 0xA0, 0xC0};
            if(i2c_.TransmitBlocking(address, half_turn, sizeof(half_turn), 10)
               != I2CHandle::Result::OK)
                return false;

            busy_      = false;
            connected_ = true;
            return true;
        }
        return false;
    }

    /** False until Connect() works, and again if the display stops answering. */
    bool IsConnected() const { return connected_; }

    uint16_t Height() const override { return kHeight; }
    uint16_t Width() const override { return kWidth; }

    void Fill(bool on) override
    {
        std::memset(pixels_, on ? 0xFF : 0x00, sizeof(pixels_));
    }

    void DrawPixel(uint_fast8_t x, uint_fast8_t y, bool on) override
    {
        if(x >= kWidth || y >= kHeight)
            return;
        uint8_t&      b    = pixels_[x + (y / 8) * kWidth];
        const uint8_t mask = 1 << (y % 8);
        b                  = on ? (b | mask) : (b & ~mask);
    }

    /** Starts sending the frame, and returns while it's still going out. Only
     *  call this once UpdateFinished() is true. */
    void Update() override
    {
        using daisy::I2CHandle;

        // Horizontal addressing, over the whole screen, from the top left.
        uint8_t home[] = {0x00, 0x20, 0x00, 0x21, 0, kWidth - 1, 0x22, 0, 7};
        if(i2c_.TransmitBlocking(address_, home, sizeof(home), 10)
           != I2CHandle::Result::OK)
        {
            connected_ = false;
            return;
        }

        uint8_t* buffer = DmaBuffer();
        buffer[0]       = 0x40; // what follows is pixels
        std::memcpy(buffer + 1, pixels_, sizeof(pixels_));
        busy_ = true;
        if(i2c_.TransmitDma(address_, buffer, kDmaSize, Finished, this)
           != I2CHandle::Result::OK)
        {
            busy_      = false;
            connected_ = false;
        }
    }

    bool UpdateFinished() override { return !busy_; }

  private:
    static constexpr int kWidth   = 128;
    static constexpr int kHeight  = 64;
    static constexpr int kDmaSize = 1 + kWidth * kHeight / 8;

    /** The DMA can't reach every memory, so this has to be in its own section. */
    static uint8_t* DmaBuffer()
    {
        static uint8_t DMA_BUFFER_MEM_SECTION buffer[kDmaSize];
        return buffer;
    }

    static void Finished(void* context, daisy::I2CHandle::Result result)
    {
        OledDma* self = static_cast<OledDma*>(context);
        if(result != daisy::I2CHandle::Result::OK)
            self->connected_ = false;
        self->busy_ = false;
    }

    daisy::I2CHandle i2c_;
    uint8_t          address_   = 0x3C;
    volatile bool    connected_ = false;
    volatile bool    busy_      = false;
    uint8_t          pixels_[kWidth * kHeight / 8];
};
