/*
 * Copyright Brian Starkey 2014 <stark3y@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of version 2 of the GNU General Public License as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#ifndef __I2C_SLAVE_DEFS__
#define __I2C_SLAVE_DEFS__

/* Set these appropriately for your platform */
#define USI_PORT PORTB
#define USI_DDR DDRB
#define I2C_SDA 0
#define I2C_SCL 2

/*
 * Space Unicorn firmware v2 — buffer-free streaming.
 *
 * The whole 8-bit register space is addressable so the app can reach the
 * user palette (0x20) and the packed index buffer (0x50-0xFF). There is no
 * per-LED RGB frame buffer any more: patterns compute each pixel on the fly
 * as the WS2812 stream is clocked out, so the LED count is limited only by
 * power and frame rate, not by RAM.
 */
#include <stdint.h>

#define I2C_N_REG 256
extern volatile uint8_t i2c_reg[];     /* I2C_N_REG + FB_EXTRA bytes (main.c) */
#define I2C_SLAVE_ADDR 0x40

#define I2C_GLOBAL_WRITE_MASK 0xFF

/* ------------------------------------------------------------------ */
/* Register map (firmware v2)                                          */
/* ------------------------------------------------------------------ */

/* Block 0 — control (0x00-0x0A) */
#define REG_CTRL      i2c_reg[0x00]
#define     CTRL_RST      (1 << 0)   /* reset to defaults                */
#define     CTRL_GLB      (1 << 1)   /* solid global colour             */
#define     CTRL_PAT_EN   (1 << 2)   /* run the pattern engine          */
#define     CTRL_IDX_EN   (1 << 3)   /* stream from the index buffer    */
#define     CTRL_SAVE     (1 << 4)   /* persist current state to EEPROM */
#define     CTRL_FB_EN    (1 << 5)   /* stream from the frame buffer (v3) */
#define     CTRL_SHOW     (1 << 6)   /* FB mode: send the frame now; clears */
#define REG_PATTERN   i2c_reg[0x01]
#define REG_SPEED     i2c_reg[0x02]  /* ticks/frame  1=fast  255=slow   */
#define REG_FALLBACK  i2c_reg[0x03]  /* EEPROM boot / inactivity pattern */
#define REG_N_LEDS_LO i2c_reg[0x04]
#define REG_N_LEDS_HI i2c_reg[0x05]
#define REG_N_COLS    i2c_reg[0x06]  /* matrix columns (0 => 8)         */
#define REG_IDLE_TO   i2c_reg[0x07]  /* inactivity timeout, s (0=off)   */
#define REG_PARAM1    i2c_reg[0x08]
#define REG_PARAM2    i2c_reg[0x09]
#define REG_PAL_SEL   i2c_reg[0x0A]  /* 0=user 16-colour, 1-7=preset    */

/* Block 1 — primary / secondary colours (WS2812 G/R/B wire order) */
#define REG_GLB_G     i2c_reg[0x10]
#define REG_GLB_R     i2c_reg[0x11]
#define REG_GLB_B     i2c_reg[0x12]
#define REG_SEC_G     i2c_reg[0x13]
#define REG_SEC_R     i2c_reg[0x14]
#define REG_SEC_B     i2c_reg[0x15]

/* Block 2 — 16-colour user palette, 16 x (G,R,B) at 0x20-0x4F */
#define PAL_BASE      0x20
#define PAL_ENTRIES   16

/* Block 3 — 4-bit packed index buffer, 0x50-0xFF (176 bytes = 352 LEDs) */
#define IDX_BASE      0x50
#define IDX_BYTES     176

/* Block 1b — frame buffer (firmware 3.0+) */
#define REG_CAPS      i2c_reg[0x0D]  /* read-only: what this firmware does */
#define     CAPS_LED_TYPE (1 << 0)   /* REG_LED_TYPE (0x0B)              */
#define     CAPS_FB       (1 << 1)   /* frame buffer, RGB888/565/444     */
#define REG_FB_FMT    i2c_reg[0x16]  /* 0 = RGB888, 1 = RGB565, 2 = RGB444 */
#define REG_FB_PTR_LO i2c_reg[0x17]  /* byte offset into the frame buffer */
#define REG_FB_PTR_HI i2c_reg[0x18]
#define FB_DATA       0x19           /* data port: fb[ptr++] (no auto-inc) */
#define REG_FB_SIZE_LO i2c_reg[0x1A] /* read-only: frame buffer bytes     */
#define REG_FB_SIZE_HI i2c_reg[0x1B]
#define REG_STACK_FREE i2c_reg[0x1C] /* read-only: least free stack seen  */

/*
 * The frame buffer starts at the palette (0x20) and runs past the end of
 * the register file: i2c_reg is FB_EXTRA bytes longer than I2C_N_REG. The
 * last PAT_SCRATCH_BYTES of it are the pattern engine's scratch (Retro
 * Blink's map, Twinkle's sparkles), unused while the frame buffer shows.
 * In FB mode the palette and index buffer hold pixels, so put them back
 * after leaving it.
 */
#define FB_BASE           PAL_BASE
#define PAT_SCRATCH_BYTES 88
#define FB_FREE_BYTES     40
#define FB_EXTRA          (FB_FREE_BYTES + PAT_SCRATCH_BYTES)
#define FB_SIZE           (I2C_N_REG - FB_BASE + FB_EXTRA)   /* 352 */

#define I2C_PORT_REG  FB_DATA
#define FB_PTR()      ((uint16_t)REG_FB_PTR_LO | ((uint16_t)REG_FB_PTR_HI << 8))
#define FB_PTR_SET(p) do { REG_FB_PTR_LO = (uint8_t)(p); REG_FB_PTR_HI = (uint8_t)((p) >> 8); } while (0)
#define I2C_PORT_WRITE(v) do { \
        uint16_t p_ = FB_PTR(); \
        if (p_ < FB_SIZE) i2c_reg[FB_BASE + p_] = (v); \
        p_++; FB_PTR_SET(p_); \
    } while (0)
static inline uint8_t I2C_PORT_READ(void)
{
    uint16_t p_ = FB_PTR();
    uint8_t v = (p_ < FB_SIZE) ? i2c_reg[FB_BASE + p_] : 0;
    p_++;
    FB_PTR_SET(p_);
    return v;
}

#endif /* __I2C_SLAVE_DEFS__ */
