#ifndef _PLAYER_UI_WRAPPER_H
#define _PLAYER_UI_WRAPPER_H

#ifdef __cplusplus
extern "C" {
#endif

#if defined __has_include
#if __has_include("lvgl.h")
#include "lvgl.h"
#elif __has_include("lvgl/lvgl.h")
#include "lvgl/lvgl.h"
#else
#include "lvgl.h"
#endif
#else
#include "lvgl.h"
#endif
#include "ui.h"
#include "PCM5101.h"
#include "ST77916.h"
#include "main_ui.h"


void start_player();

#endif