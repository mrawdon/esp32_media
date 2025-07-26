
#include "ST77916.h"
#include "PCF85063.h"
#include "SD_MMC.h"
#include "Wireless.h"
#include "TCA9554PWR.h"
#include "lv_example_get_started.h"
#include "BAT_Driver.h"
#include "PCM5101.h"
#include "MIC_Speech.h"
#include "main_ui.h"

void Driver_Loop(void *parameter)
{
    Wireless_Init();
    //WIFI_CONNECT("zosephina","eatspoop");
    while(1)
    {
        PCF85063_Loop();
        BAT_Get_Volts();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    vTaskDelete(NULL);
}
void Driver_Init(void)
{
    Flash_Searching();
    BAT_Init();
    I2C_Init();
    EXIO_Init();                    // Example Initialize EXIO
    PCF85063_Init();
    xTaskCreatePinnedToCore(
        Driver_Loop, 
        "Other Driver task",
        4096, 
        NULL, 
        3, 
        NULL, 
        0);
}
void app_main(void)
{
    Driver_Init();

    SD_Init();
    LCD_Init();
    Audio_Init();
    //MIC_Speech_init();
    //Play_Music("/sdcard","audio_files/Geronimo Stilton/1 Lost Treasure of the Emeral Eye/1-01 Intro.mp3");
    LVGL_Init();   // returns the screen object

// /********************* Demo *********************/
    main_ui_init();


    while (1) {
        // raise the task priority of LVGL and/or reduce the handler period can improve the performance
        vTaskDelay(pdMS_TO_TICKS(10));
        // The task running lv_timer_handler should have lower priority than that running `lv_tick_inc`
        lv_timer_handler();
    }
}






