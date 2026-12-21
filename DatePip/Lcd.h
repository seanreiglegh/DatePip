// =============================================================================
//  DatePip Rev 4 — Lcd.h
//  Revision: 4.3.2
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
// -----------------------------------------------------------------------------
//  LovyanGFX display + touch for the selected board (see Config.h).
//
//  Freenove FNK0104B: ILI9341V 2.8" IPS on SPI2, FT6336U capacitive touch on
//  I2C. Pins and panel settings from Random Nerd Tutorials' FNK0104B guide:
//  invert = true (IPS), BGR order, offset_rotation 2 so setRotation(1) is
//  landscape, touch X and Y mirrored relative to the panel.
//
//  ESP32-2432S028R: LovyanGFX's own board detection, limited to the two CYD
//  panel variants (ILI9341 and ST7789).
// -----------------------------------------------------------------------------
//  Revision history (most recent first)
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header.
//    4.3.1 2026-12-19 Renamed DateStamp -> DatePip (header only).
//    4.1  2026-12-19  Added explicit LGFX class for the Freenove FNK0104B.
//    4.0  2026-12-18  Initial version for Rev 4 (CYD only).
// =============================================================================
#pragma once

#include "Config.h"

#define LGFX_USE_V1

#if defined(DS_BOARD_CYD)

#define LGFX_ESP32_2432S028
#include <LovyanGFX.hpp>
#include <LGFX_AUTODETECT.hpp>

#else  // DS_BOARD_FNK0104B

#include <LovyanGFX.hpp>

class LGFX : public lgfx::LGFX_Device {
 public:
  LGFX() {
    {
      auto cfg        = bus_.config();
      cfg.spi_host    = SPI2_HOST;
      cfg.spi_mode    = 0;
      cfg.freq_write  = 40000000;
      cfg.freq_read   = 16000000;
      cfg.spi_3wire   = false;
      cfg.use_lock    = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk    = 12;
      cfg.pin_mosi    = 11;
      cfg.pin_miso    = 13;
      cfg.pin_dc      = 46;
      bus_.config(cfg);
      panel_.setBus(&bus_);
    }
    {
      auto cfg             = panel_.config();
      cfg.pin_cs           = 10;
      cfg.pin_rst          = -1;   // shares the ESP32-S3 reset line
      cfg.pin_busy         = -1;
      cfg.panel_width      = 240;
      cfg.panel_height     = 320;
      cfg.offset_x         = 0;
      cfg.offset_y         = 0;
      cfg.offset_rotation  = 2;
      cfg.readable         = true;
      cfg.invert           = true;   // IPS panel
      cfg.rgb_order        = false;  // BGR
      cfg.dlen_16bit       = false;
      cfg.bus_shared       = false;
      panel_.config(cfg);
    }
    {
      auto cfg        = light_.config();
      cfg.pin_bl      = 45;
      cfg.invert      = false;
      cfg.freq        = 44100;
      cfg.pwm_channel = 7;
      light_.config(cfg);
      panel_.setLight(&light_);
    }
    {
      auto cfg            = touch_.config();
      cfg.x_min           = 239;   // touch X is mirrored relative to the panel
      cfg.x_max           = 0;
      cfg.y_min           = 319;
      cfg.y_max           = 0;
      cfg.pin_int         = 17;
      cfg.pin_rst         = 18;
      cfg.bus_shared      = false;
      cfg.offset_rotation = 0;
      cfg.i2c_port        = 1;
      cfg.i2c_addr        = 0x38;  // FT6336U
      cfg.pin_sda         = 16;
      cfg.pin_scl         = 15;
      cfg.freq            = 400000;
      touch_.config(cfg);
      panel_.setTouch(&touch_);
    }
    setPanel(&panel_);
  }

 private:
  lgfx::Panel_ILI9341 panel_;
  lgfx::Bus_SPI       bus_;
  lgfx::Light_PWM     light_;
  lgfx::Touch_FT5x06  touch_;
};

#endif

extern LGFX lcd;
