#include "ili9341_touch.h"

#define READ_X 0xD0
#define READ_Y 0x90

/* ============================================================================
 * PLATFORM-SPECIFIC LOW-LEVEL FUNCTIONS
 * ============================================================================
 * These functions contain hardware-specific code for STM32 HAL.
 * When porting to a different platform, modify these functions to use the
 * appropriate HAL/driver functions for your target platform (GPIO, SPI, Delay).
 * ============================================================================
 */

static void ILI9341_TouchSelect()
{
    gpio_put(ILI9341_TOUCH_CS_Pin, 0);
}

void ILI9341_TouchUnselect()
{
    gpio_put(ILI9341_TOUCH_CS_Pin, 1);
}

static void ILI9341_TouchWrite(uint8_t *buff, size_t buff_size)
{
    spi_write_blocking(ILI9341_TOUCH_SPI_PORT, buff, buff_size);
}

static void ILI9341_TouchRead(uint8_t *buff, size_t buff_size)
{
    // SPI is full-duplex, need to send dummy bytes to generate clock
    static uint8_t dummy_tx[16] = {0};
    spi_write_read_blocking(ILI9341_TOUCH_SPI_PORT, dummy_tx, buff, buff_size);
}

/* ============================================================================
 * TOUCH CONTROLLER INTERFACE
 * ============================================================================
 */

bool ILI9341_TouchPressed()
{
    return gpio_get(ILI9341_TOUCH_IRQ_Pin) == 0;
}

bool ILI9341_TouchGetCoordinates(uint16_t *x, uint16_t *y)
{
    uint8_t cmd_read_x = READ_X;
    uint8_t cmd_read_y = READ_Y;

    ILI9341_TouchSelect();

    uint32_t avg_x = 0;
    uint32_t avg_y = 0;
    uint8_t nsamples = 0;

    for (uint8_t i = 0; i < 16; i++)
    {
        if (!ILI9341_TouchPressed())
            break;

        nsamples++;

        uint8_t y_raw[2];
        ILI9341_TouchWrite(&cmd_read_y, 1);
        ILI9341_TouchRead(y_raw, sizeof(y_raw));

        uint8_t x_raw[2];
        ILI9341_TouchWrite(&cmd_read_x, 1);
        ILI9341_TouchRead(x_raw, sizeof(x_raw));

        avg_x += (((uint16_t)x_raw[0]) << 8) | ((uint16_t)x_raw[1]);
        avg_y += (((uint16_t)y_raw[0]) << 8) | ((uint16_t)y_raw[1]);
    }

    ILI9341_TouchUnselect();

    if (nsamples < 16)
        return false;

    uint32_t raw_x = (avg_x / 16);
    if (raw_x < ILI9341_TOUCH_MIN_RAW_X)
        raw_x = ILI9341_TOUCH_MIN_RAW_X;
    if (raw_x > ILI9341_TOUCH_MAX_RAW_X)
        raw_x = ILI9341_TOUCH_MAX_RAW_X;

    uint32_t raw_y = (avg_y / 16);
    if (raw_y < ILI9341_TOUCH_MIN_RAW_Y)
        raw_y = ILI9341_TOUCH_MIN_RAW_Y;
    if (raw_y > ILI9341_TOUCH_MAX_RAW_Y)
        raw_y = ILI9341_TOUCH_MAX_RAW_Y;

    // Uncomment this line to calibrate touchscreen:
    // UART_Printf("raw_x = %d, raw_y = %d\r\n", x, y);

    *x = (raw_x - ILI9341_TOUCH_MIN_RAW_X) * ILI9341_TOUCH_SCALE_X /
         (ILI9341_TOUCH_MAX_RAW_X - ILI9341_TOUCH_MIN_RAW_X);
    *y = (raw_y - ILI9341_TOUCH_MIN_RAW_Y) * ILI9341_TOUCH_SCALE_Y /
         (ILI9341_TOUCH_MAX_RAW_Y - ILI9341_TOUCH_MIN_RAW_Y);

    return true;
}