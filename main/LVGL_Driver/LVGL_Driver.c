#include "LVGL_Driver.h"

static const char *TAG_LVGL = "LVGL";

lv_display_t *disp;

/* These must exist somewhere in your project */
extern esp_lcd_panel_handle_t panel_handle;
extern esp_lcd_touch_handle_t tp;


/**********************
 * LVGL Tick
 **********************/
void example_increase_lvgl_tick(void *arg)
{
    lv_tick_inc(EXAMPLE_LVGL_TICK_PERIOD_MS);
}


/**********************
 * Flush Callback (LVGL v9)
 **********************/
void example_lvgl_flush_cb(lv_display_t *display,
                           const lv_area_t *area,
                           uint8_t *px_map)
{
    esp_lcd_panel_handle_t panel =
        (esp_lcd_panel_handle_t) lv_display_get_user_data(display);

    esp_lcd_panel_draw_bitmap(panel,
                              area->x1,
                              area->y1,
                              area->x2 + 1,
                              area->y2 + 1,
                              (lv_color_t *)px_map);

    lv_display_flush_ready(display);
}


/**********************
 * Touch Read (v9 API)
 **********************/
void example_touchpad_read(lv_indev_t * indev,
                           lv_indev_data_t * data)
{
    esp_lcd_touch_handle_t touch =
        (esp_lcd_touch_handle_t) lv_indev_get_user_data(indev);

    uint16_t x[5];
    uint16_t y[5];
    uint8_t cnt = 0;

    esp_lcd_touch_read_data(touch);

    bool pressed =
        esp_lcd_touch_get_coordinates(touch,
                                      x,
                                      y,
                                      NULL,
                                      &cnt,
                                      5);

    if (pressed && cnt > 0) {
        data->point.x = x[0];
        data->point.y = y[0];
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}


/**********************
 * Rotation Update (v9)
 **********************/
void example_lvgl_port_update_callback(lv_event_t * e)
{
    lv_display_t *display = lv_event_get_target(e);

    esp_lcd_panel_handle_t panel =
        (esp_lcd_panel_handle_t) lv_display_get_user_data(display);

    lv_display_rotation_t rot =
        lv_display_get_rotation(display);

    switch (rot) {

    case LV_DISPLAY_ROTATION_0:
        esp_lcd_panel_swap_xy(panel, false);
        esp_lcd_panel_mirror(panel, true, false);
        break;

    case LV_DISPLAY_ROTATION_90:
        esp_lcd_panel_swap_xy(panel, true);
        esp_lcd_panel_mirror(panel, true, true);
        break;

    case LV_DISPLAY_ROTATION_180:
        esp_lcd_panel_swap_xy(panel, false);
        esp_lcd_panel_mirror(panel, false, true);
        break;

    case LV_DISPLAY_ROTATION_270:
        esp_lcd_panel_swap_xy(panel, true);
        esp_lcd_panel_mirror(panel, false, false);
        break;
    }
}


/**********************
 * LVGL Init (v9)
 **********************/
void LVGL_Init(void)
{
    ESP_LOGI(TAG_LVGL, "Initialize LVGL");
    lv_init();

    /* Allocate draw buffers */
    lv_color_t *buf1 =
        heap_caps_malloc(LVGL_BUF_LEN*sizeof(lv_color_t),
                         MALLOC_CAP_SPIRAM);

    lv_color_t *buf2 =
        heap_caps_malloc(LVGL_BUF_LEN*sizeof(lv_color_t),
                         MALLOC_CAP_SPIRAM);

    assert(buf1);
    assert(buf2);

    ESP_LOGI(TAG_LVGL, "Create LVGL display");

    disp = lv_display_create(EXAMPLE_LCD_WIDTH,
                             EXAMPLE_LCD_HEIGHT);

    lv_display_set_buffers(disp,
                           buf1,
                           buf2,
                           LVGL_BUF_LEN*sizeof(lv_color_t),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_display_set_flush_cb(disp,
                            example_lvgl_flush_cb);

    lv_display_set_user_data(disp,
                             panel_handle);

    lv_display_add_event_cb(disp,
                            example_lvgl_port_update_callback,
                            LV_EVENT_SIZE_CHANGED,
                            NULL);


    ESP_LOGI(TAG_LVGL,"Register touch input");

    lv_indev_t * indev = lv_indev_create();

    lv_indev_set_type(indev,
                      LV_INDEV_TYPE_POINTER);

    lv_indev_set_read_cb(indev,
                         example_touchpad_read);

    lv_indev_set_user_data(indev,
                           tp);

    lv_indev_set_display(indev,
                         disp);


    /**********************
     * LVGL Tick Timer
     **********************/
    ESP_LOGI(TAG_LVGL,"Install LVGL tick");

    const esp_timer_create_args_t timer_args = {
        .callback = example_increase_lvgl_tick,
        .name = "lvgl_tick"
    };

    esp_timer_handle_t timer = NULL;

    ESP_ERROR_CHECK(esp_timer_create(&timer_args,
                                     &timer));

    ESP_ERROR_CHECK(esp_timer_start_periodic(
                        timer,
                        EXAMPLE_LVGL_TICK_PERIOD_MS * 1000));
}
