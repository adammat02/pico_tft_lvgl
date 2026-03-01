#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"

#include "ili9341.h"
#include "ili9341_touch.h"
#include "fonts.h"
#include "testimg.h"

#include "lvgl.h"

#define BYTES_PER_PIXEL (LV_COLOR_FORMAT_GET_SIZE(LV_COLOR_FORMAT_RGB565))

uint16_t x;
uint16_t y;

void init()
{
    spi_init(ILI9341_SPI_PORT, 1000 * 1000 * 10);
    gpio_set_function(ILI9341_MOSI_Pin, GPIO_FUNC_SPI);
    gpio_set_function(ILI9341_SCK_Pin, GPIO_FUNC_SPI);
    spi_set_format(
        ILI9341_SPI_PORT,
        8,
        SPI_CPOL_0,
        SPI_CPHA_0,
        SPI_MSB_FIRST);

    gpio_init(ILI9341_CS_Pin);
    gpio_set_dir(ILI9341_CS_Pin, GPIO_OUT);

    gpio_init(ILI9341_RES_Pin);
    gpio_set_dir(ILI9341_RES_Pin, GPIO_OUT);

    gpio_init(ILI9341_DC_Pin);
    gpio_set_dir(ILI9341_DC_Pin, GPIO_OUT);

    spi_init(ILI9341_TOUCH_SPI_PORT, 1000 * 1000 / 2);
    gpio_set_function(ILI9341_TOUCH_MOSI_Pin, GPIO_FUNC_SPI);
    gpio_set_function(ILI9341_TOUCH_MISO_Pin, GPIO_FUNC_SPI);
    gpio_set_function(ILI9341_TOUCH_SCK_Pin, GPIO_FUNC_SPI);
    spi_set_format(
        ILI9341_TOUCH_SPI_PORT,
        8,
        SPI_CPOL_0,
        SPI_CPHA_0,
        SPI_MSB_FIRST);

    gpio_init(ILI9341_TOUCH_CS_Pin);
    gpio_set_dir(ILI9341_TOUCH_CS_Pin, GPIO_OUT);

    gpio_init(ILI9341_TOUCH_IRQ_Pin);
    gpio_set_dir(ILI9341_TOUCH_IRQ_Pin, GPIO_IN);
    gpio_pull_up(ILI9341_TOUCH_IRQ_Pin);
}

void my_flush_cb(lv_display_t *display, const lv_area_t *area, uint8_t *px_map)
{
    const uint16_t w = (uint16_t)(area->x2 - area->x1 + 1);
    const uint16_t h = (uint16_t)(area->y2 - area->y1 + 1);
    uint32_t pixels = w * h;

    uint8_t *buf8 = px_map;

    while (pixels >= 2)
    {
        uint32_t val = *(uint32_t *)buf8;
        *(uint32_t *)buf8 = __builtin_bswap32(val) >> 16 | __builtin_bswap32(val) << 16;
        buf8 += 4;
        pixels -= 2;
    }

    if (pixels)
    {
        uint16_t val = *(uint16_t *)buf8;
        *(uint16_t *)buf8 = __builtin_bswap16(val);
    }

    ILI9341_DrawImage((uint16_t)area->x1, (uint16_t)area->y1, w, h, (uint16_t *)px_map);
    lv_display_flush_ready(display);
}

static uint32_t my_tick_get(void)
{
    return (uint32_t)(time_us_64() / 1000);
}


void touch_read(lv_indev_t * indev, lv_indev_data_t * data)
{
    if(ILI9341_TouchPressed()) {
        ILI9341_TouchGetCoordinates(&x, &y);
        data->point.x = x;
        data->point.y = y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}


static void event_cb(lv_event_t * e)
{
    /*The original target of the event. Can be the buttons or the container*/
    lv_obj_t * target = lv_event_get_target_obj(e);

    /*The current target is always the container as the event is added to it*/
    lv_obj_t * cont = lv_event_get_current_target_obj(e);

    /*If container was clicked do nothing*/
    if(target == cont) return;

    /*Make the clicked buttons red*/
    lv_obj_set_style_bg_color(target, lv_palette_main(LV_PALETTE_RED), 0);
}

/**
 * Demonstrate event bubbling
 */
void lv_example_event_bubble(void)
{

    lv_obj_t * cont = lv_obj_create(lv_screen_active());
    lv_obj_set_size(cont, 290, 200);
    lv_obj_center(cont);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_ROW_WRAP);

    uint32_t i;
    for(i = 0; i < 30; i++) {
        lv_obj_t * btn = lv_button_create(cont);
        lv_obj_set_size(btn, 70, 50);
        lv_obj_add_flag(btn, LV_OBJ_FLAG_EVENT_BUBBLE);

        lv_obj_t * label = lv_label_create(btn);
        lv_label_set_text_fmt(label, "%" LV_PRIu32, i);
        lv_obj_center(label);
    }

    lv_obj_add_event_cb(cont, event_cb, LV_EVENT_CLICKED, NULL);
}



int main()
{
    stdio_init_all();
    init();

    lv_init();

    ILI9341_TouchUnselect();
    ILI9341_Init();

    lv_tick_set_cb(my_tick_get);
    lv_display_t *display1 = lv_display_create(ILI9341_WIDTH, ILI9341_HEIGHT);
    static uint8_t buf1[ILI9341_WIDTH * ILI9341_HEIGHT / 10 * BYTES_PER_PIXEL];
    lv_display_set_buffers(display1, buf1, NULL, sizeof(buf1), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display1, my_flush_cb);

    lv_indev_t * indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, touch_read);

    lv_example_event_bubble();

    while (true)
    {
        uint32_t time_till_next = lv_timer_handler();
        if (time_till_next == LV_NO_TIMER_READY)
            time_till_next = LV_DEF_REFR_PERIOD; /*handle LV_NO_TIMER_READY. Another option is to `sleep` for longer*/
        sleep_ms(time_till_next);
    }
}
