#ifndef MAIN_UI_H
#define MAIN_UI_H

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


#include "csv.h"
#include "image_resources.h"
#include <sys/unistd.h>

#include <string.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include "esp_vfs_fat.h"
#include "dirent.h"
#include "sdmmc_cmd.h"
#include "driver/sdmmc_host.h"
#include "esp_log.h" 
#include <errno.h>

#include "esp_flash.h"    
#include "SD_MMC.h"    
#include "player_ui.h"


struct Author{
    char name[100];
    int id;
    int thumb_id;
};

struct Album{
    char title[200];
    int id;
    int artistId;
    int thumb_id;
};

struct Track{
    int albumId;
    int duration;
    int sortIndex;
    char file[100];
};

extern struct Author* authors;
extern struct Album* albums;
extern struct Track* tracks;
extern struct Author* selected_author;
extern struct Album* selected_album ;

extern int num_authors;
extern int num_albums;
extern int num_tracks;

void track_cleared();
void main_ui_init(void);
void show_authors_page();
void load_authors();
void load_albums();
void load_tracks();
void show_albums_page();


#ifdef __cplusplus
} /*extern "C"*/
#endif
#endif