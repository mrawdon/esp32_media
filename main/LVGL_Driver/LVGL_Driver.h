#pragma once
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_err.h"
#include "esp_log.h"
#include "lvgl.h"
#include "demos/lv_demos.h"

#include "ST77916.h"

#define LVGL_BUF_LEN  (EXAMPLE_LCD_WIDTH * EXAMPLE_LCD_HEIGHT/20)
#define EXAMPLE_LVGL_TICK_PERIOD_MS    2

/* LVGL v9 uses lv_display_t instead of lv_disp_t */
extern lv_display_t *disp;

void example_lvgl_flush_cb(lv_display_t *display,
                           const lv_area_t *area,
                           uint8_t *px_map);

/* Rotation update event callback */
void example_lvgl_port_update_callback(lv_event_t * e);

void example_increase_lvgl_tick(void *arg);

void LVGL_Init(void);
