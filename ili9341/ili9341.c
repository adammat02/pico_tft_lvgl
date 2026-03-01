/* vim: set ai et ts=4 sw=4: */
#include "ili9341.h"

#define DELAY 0x80
#define BUFF_SIZE ((ILI9341_WIDTH * ILI9341_HEIGHT) / 10)
#define REV16(x) (((x & 0xFF) << 8) | ((x & 0xFF00) >> 8))

static uint16_t line_buffer[BUFF_SIZE];

// Init command list based on https://github.com/martnak/STM32-ILI9341
static const uint8_t ili9341_init_cmds[] = {
    21, // 21 commands in list
    ILI9341_SWRESET,
    DELAY, // Software reset, 0 args, w/delay
    255,   // 1000 ms delay
    ILI9341_PWCTRA,
    5, // Power control A, 5 args, no delay
    0x39,
    0x2C,
    0x00,
    0x34,
    0x02,
    ILI9341_PWCTRB,
    3, // Power control B, 3 args, no delay
    0x00,
    0xC1,
    0x30,
    ILI9341_DTCA,
    3, // Driver timing control A, 3 args, no delay
    0x85,
    0x00,
    0x78,
    ILI9341_DTCB,
    2, // Driver timing control B, 2 args, no delay
    0x00,
    0x00,
    ILI9341_POWER_SEQ,
    4, // Power on sequence control, 4 args, no delay
    0x64,
    0x03,
    0x12,
    0x81,
    ILI9341_PRC,
    1, // Pump ratio control, 1 arg, no delay
    0x20,
    ILI9341_PWCTR1,
    1, // Power control VRH[5:0], 1 arg, no delay
    0x23,
    ILI9341_PWCTR2,
    1, // Power control SAP[2:0];BT[3:0], 1 arg, no delay
    0x10,
    ILI9341_VMCTR1,
    2, // VCM control, 2 args, no delay
    0x3E,
    0x28,
    ILI9341_VMCTR2,
    1, // VCM control 2, 1 arg, no delay
    0x86,
    ILI9341_MADCTL,
    1, // Memory access control, 1 arg, no delay
    ILI9341_ROTATION,
    ILI9341_PIXFMT,
    1, // Pixel format, 1 arg, no delay
    0x55,
    ILI9341_FRMCTR1,
    2, // Frame rate control, 2 args, no delay
    0x00,
    0x18,
    ILI9341_DFUNCTR,
    3, // Display function control, 3 args, no delay
    0x08,
    0x82,
    0x27,
    ILI9341_3GAMMA_EN,
    1, // 3Gamma function disable, 1 arg, no delay
    0x00,
    ILI9341_GAMMASET,
    1, // Gamma curve selected, 1 arg, no delay
    0x01,
    ILI9341_GMCTRP1,
    15, // Positive gamma correction, 15 args, no delay
    0x0F,
    0x31,
    0x2B,
    0x0C,
    0x0E,
    0x08,
    0x4E,
    0xF1,
    0x37,
    0x07,
    0x10,
    0x03,
    0x0E,
    0x09,
    0x00,
    ILI9341_GMCTRN1,
    15, // Negative gamma correction, 15 args, no delay
    0x00,
    0x0E,
    0x14,
    0x03,
    0x11,
    0x07,
    0x31,
    0xC1,
    0x48,
    0x08,
    0x0F,
    0x0C,
    0x31,
    0x36,
    0x0F,
    ILI9341_SLPOUT,
    DELAY, // Exit sleep, 0 args, w/delay
    120,   // 120 ms delay
    ILI9341_DISPON,
    0, // Turn on display, 0 args, no delay
};

/* ============================================================================
 * PLATFORM-SPECIFIC LOW-LEVEL FUNCTIONS
 * ============================================================================
 * These functions contain hardware-specific code for STM32 HAL.
 * When porting to a different platform, modify these functions to use the
 * appropriate HAL/driver functions for your target platform (GPIO, SPI, Delay).
 * ============================================================================
 */

static void ILI9341_Select() {
  gpio_put(ILI9341_CS_Pin, 0);
}

void ILI9341_Unselect() {
  gpio_put(ILI9341_CS_Pin, 1);
}

static void ILI9341_Reset() {
  gpio_put(ILI9341_RES_Pin, 0);
  sleep_ms(5);
  gpio_put(ILI9341_RES_Pin, 1);
}

static void ILI9341_WriteCommand(uint8_t cmd) {
  gpio_put(ILI9341_DC_Pin, 0);
  spi_write_blocking(ILI9341_SPI_PORT, &cmd, sizeof(cmd));
  gpio_put(ILI9341_DC_Pin, 1);
}

static void ILI9341_WriteData(uint8_t *buff, size_t buff_size) {
  spi_write_blocking(ILI9341_SPI_PORT, buff, buff_size);
}

/* ============================================================================
 * DISPLAY COMMUNICATION HELPERS
 * ============================================================================
 */

static void ILI9341_ExecuteCommandList(const uint8_t *addr) {
  uint8_t numCommands, numArgs;
  uint16_t ms;

  numCommands = *addr++;
  while (numCommands--) {
    uint8_t cmd = *addr++;
    ILI9341_WriteCommand(cmd);

    numArgs = *addr++;
    // If high bit set, delay follows args
    ms = numArgs & DELAY;
    numArgs &= ~DELAY;
    if (numArgs) {
      ILI9341_WriteData((uint8_t *)addr, numArgs);
      addr += numArgs;
    }

    if (ms) {
      ms = *addr++;
      if (ms == 255)
        ms = 1000;
      sleep_ms(ms);
    }
  }
}

static void ILI9341_SetAddressWindow(uint16_t x0, uint16_t y0, uint16_t x1,
                                     uint16_t y1) {
  // column address set
  ILI9341_WriteCommand(ILI9341_CASET);
  {
    uint16_t coords[2] = {REV16(x0), REV16(x1)};
    ILI9341_WriteData((uint8_t *)coords, 4);
  }

  // row address set
  ILI9341_WriteCommand(ILI9341_RASET);
  {
    uint16_t coords[2] = {REV16(y0), REV16(y1)};
    ILI9341_WriteData((uint8_t *)coords, 4);
  }

  // write to RAM
  ILI9341_WriteCommand(ILI9341_RAMWR);
}

/* ============================================================================
 * PUBLIC API FUNCTIONS
 * ============================================================================
 */

void ILI9341_Init() {
  ILI9341_Select();
  ILI9341_Reset();
  ILI9341_ExecuteCommandList(ili9341_init_cmds);
  ILI9341_Unselect();
}

void ILI9341_DrawPixel(uint16_t x, uint16_t y, uint16_t color) {
  if ((x >= ILI9341_WIDTH) || (y >= ILI9341_HEIGHT))
    return;

  ILI9341_Select();

  ILI9341_SetAddressWindow(x, y, x + 1, y + 1);
  uint16_t pixel = REV16(color);
  ILI9341_WriteData((uint8_t *)&pixel, 2);

  ILI9341_Unselect();
}

static void ILI9341_WriteChar(uint16_t x, uint16_t y, char ch, FontDef font,
                              uint16_t color, uint16_t bgcolor, uint8_t size) {
  uint32_t i, b, j;
  uint16_t data;
  uint16_t count = 0;
  uint8_t scale_x, scale_y;

  if (size == 0)
    size = 1; // Minimum size is 1

  // Calculate scaled dimensions
  uint16_t scaled_width = font.width * size;
  uint16_t scaled_height = font.height * size;

  ILI9341_SetAddressWindow(x, y, x + scaled_width - 1, y + scaled_height - 1);

  for (i = 0; i < font.height; i++) {
    b = font.data[(ch - 32) * font.height + i];

    // Repeat each row 'size' times for vertical scaling
    for (scale_y = 0; scale_y < size; scale_y++) {
      for (j = 0; j < font.width; j++) {
        if ((b << j) & 0x8000) {
          data = REV16(color);
        } else {
          data = REV16(bgcolor);
        }

        // Repeat each pixel 'size' times for horizontal scaling
        for (scale_x = 0; scale_x < size; scale_x++) {
          line_buffer[count] = data;
          count++;
          if (count == BUFF_SIZE) {
            ILI9341_WriteData((uint8_t *)line_buffer, count * 2);
            count = 0;
          }
        }
      }
    }
  }
  if (count != 0) {
    ILI9341_WriteData((uint8_t *)line_buffer, count * 2);
  }
}

void ILI9341_WriteString(uint16_t x, uint16_t y, const char *str, FontDef font,
                         uint16_t color, uint16_t bgcolor, uint8_t size) {
  if (size == 0)
    size = 1; // Minimum size is 1

  uint16_t scaled_width = font.width * size;
  uint16_t scaled_height = font.height * size;

  ILI9341_Select();

  while (*str) {
    if (x + scaled_width > ILI9341_WIDTH) {
      x = 0;
      y += scaled_height;

      if (*str == ' ') {
        // skip spaces in the beginning of the new line
        str++;
        continue;
      }
    }

    // Skip drawing if character would be completely off screen vertically
    if (y >= ILI9341_HEIGHT) {
      break;
    }

    ILI9341_WriteChar(x, y, *str, font, color, bgcolor, size);
    x += scaled_width;
    str++;
  }

  ILI9341_Unselect();
}

void ILI9341_FillRectangle(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                           uint16_t color) {
  // clipping
  if ((x >= ILI9341_WIDTH) || (y >= ILI9341_HEIGHT))
    return;
  if ((x + w - 1) >= ILI9341_WIDTH)
    w = ILI9341_WIDTH - x;
  if ((y + h - 1) >= ILI9341_HEIGHT)
    h = ILI9341_HEIGHT - y;

  ILI9341_Select();
  ILI9341_SetAddressWindow(x, y, x + w - 1, y + h - 1);

  // Prepare whole line in a single buffer
  uint16_t pixel = REV16(color);
  uint16_t count = 0;
  uint32_t total_pixels = (uint32_t)w * h;

  for (uint32_t i = 0; i < total_pixels; ++i) {
    line_buffer[count] = pixel;
    count++;
    if (count == BUFF_SIZE) {
      ILI9341_WriteData((uint8_t *)line_buffer, count * 2);
      count = 0;
    }
  }
  if (count != 0) {
    ILI9341_WriteData((uint8_t *)line_buffer, count * 2);
  }
  ILI9341_Unselect();
}

void ILI9341_FillScreen(uint16_t color) {
  ILI9341_FillRectangle(0, 0, ILI9341_WIDTH, ILI9341_HEIGHT, color);
}

void ILI9341_DrawVLine(uint16_t x, uint16_t y, uint16_t l, uint16_t color) {
  if ((x >= ILI9341_WIDTH) || (y >= ILI9341_HEIGHT))
    return;
  if ((y + l - 1) >= ILI9341_HEIGHT)
    return;

  uint16_t pixel = REV16(color);
  for (uint8_t i = 0; i < l; ++i)
    line_buffer[i] = pixel;

  ILI9341_Select();
  ILI9341_SetAddressWindow(x, y, x, y + l - 1);
  ILI9341_WriteData((uint8_t *)line_buffer, sizeof(uint16_t) * l);
  ILI9341_Unselect();
}

void ILI9341_DrawHLine(uint16_t x, uint16_t y, uint16_t l, uint16_t color) {
  if ((x >= ILI9341_WIDTH) || (y >= ILI9341_HEIGHT))
    return;
  if ((x + l - 1) >= ILI9341_WIDTH)
    return;

  uint16_t pixel = REV16(color);
  for (uint8_t i = 0; i < l; ++i)
    line_buffer[i] = pixel;

  ILI9341_Select();
  ILI9341_SetAddressWindow(x, y, x + l - 1, y);
  ILI9341_WriteData((uint8_t *)line_buffer, sizeof(uint16_t) * l);
  ILI9341_Unselect();
}

void ILI9341_DrawFrame(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                       uint16_t color) {
  if ((x >= ILI9341_WIDTH) || (y >= ILI9341_HEIGHT))
    return;
  if ((x + w - 1) >= ILI9341_WIDTH)
    w = ILI9341_WIDTH - x;
  if ((y + h - 1) >= ILI9341_HEIGHT)
    h = ILI9341_HEIGHT - y;

  ILI9341_DrawHLine(x, y, w, color);
  ILI9341_DrawHLine(x, y + h - 1, w, color);
  ILI9341_DrawVLine(x, y, h, color);
  ILI9341_DrawVLine(x + w - 1, y, h, color);
}

static inline void plot8(uint16_t xc, uint16_t yc, uint16_t x, uint16_t y,
                         uint16_t color) {
  ILI9341_DrawPixel(xc + x, yc + y, color);
  ILI9341_DrawPixel(xc - x, yc + y, color);
  ILI9341_DrawPixel(xc + x, yc - y, color);
  ILI9341_DrawPixel(xc - x, yc - y, color);

  ILI9341_DrawPixel(xc + y, yc + x, color);
  ILI9341_DrawPixel(xc - y, yc + x, color);
  ILI9341_DrawPixel(xc + y, yc - x, color);
  ILI9341_DrawPixel(xc - y, yc - x, color);
}

void ILI9341_DrawCircle(uint16_t xc, uint16_t yc, uint16_t r, uint16_t color) {
  uint16_t x = 0;
  uint16_t y = r;
  uint16_t d = 1 - r;

  plot8(xc, yc, x, y, color);

  while (x < y) {
    x++;
    if (d < 0) {
      d += (2 * x + 1);
    } else {
      y--;
      d += (2 * (x - y) + 1);
    }
    plot8(xc, yc, x, y, color);
  }
}

void ILI9341_FillCircle(uint16_t xc, uint16_t yc, uint16_t r, uint16_t color) {
  uint16_t x = 0;
  uint16_t y = r;
  uint16_t d = 1 - r;

  ILI9341_DrawHLine(xc - r, yc, 2 * r + 1, color);

  while (x < y) {
    x++;
    if (d < 0) {
      d += (2 * x + 1);
    } else {
      y--;
      d += (2 * (x - y) + 1);
    }

    ILI9341_DrawHLine(xc - x, yc + y, 2 * x + 1, color);
    ILI9341_DrawHLine(xc - x, yc - y, 2 * x + 1, color);
    ILI9341_DrawHLine(xc - y, yc + x, 2 * y + 1, color);
    ILI9341_DrawHLine(xc - y, yc - x, 2 * y + 1, color);
  }
}

void ILI9341_DrawImage(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                       const uint16_t *data) {
  if ((x >= ILI9341_WIDTH) || (y >= ILI9341_HEIGHT))
    return;
  if ((x + w - 1) >= ILI9341_WIDTH)
    return;
  if ((y + h - 1) >= ILI9341_HEIGHT)
    return;

  ILI9341_Select();
  ILI9341_SetAddressWindow(x, y, x + w - 1, y + h - 1);
  ILI9341_WriteData((uint8_t *)data, sizeof(uint16_t) * w * h);
  ILI9341_Unselect();
}

static inline uint8_t read_1bpp(const uint8_t *bmp, int w, int x, int y) {
  const int bytes_per_row = (w + 7) >> 3;
  const int idx = y * bytes_per_row + (x >> 3);
  return (bmp[idx] & (1u << (7 - (x & 7)))) != 0;
}

void ILI9341_DrawBitmap(uint16_t x, uint16_t y, const uint8_t *data, uint16_t w,
                        uint16_t h, uint16_t color, uint16_t bg_color) {
  if ((x >= ILI9341_WIDTH) || (y >= ILI9341_HEIGHT))
    return;
  if ((x + w - 1) >= ILI9341_WIDTH)
    return;
  if ((y + h - 1) >= ILI9341_HEIGHT)
    return;

  ILI9341_Select();
  ILI9341_SetAddressWindow(x, y, x + w - 1, y + h - 1);

  uint16_t count = 0;

  for (uint16_t i = 0; i < h; i++) {
    for (uint16_t j = 0; j < w; j++) {

      uint8_t on = read_1bpp(data, w, j, i);
      line_buffer[count] = on ? REV16(color) : REV16(bg_color);
      count++;

      if (count == BUFF_SIZE) {
        ILI9341_WriteData((uint8_t *)line_buffer, count * 2);
        count = 0;
      }
    }
  }

  if (count != 0) {
    ILI9341_WriteData((uint8_t *)line_buffer, count * 2);
  }

  ILI9341_Unselect();
}

void ILI9341_InvertColors(bool invert) {
  ILI9341_Select();
  ILI9341_WriteCommand(invert ? ILI9341_INVON : ILI9341_INVOFF);
  ILI9341_Unselect();
}
