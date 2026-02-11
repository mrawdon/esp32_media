
#include "ST77916.h"
#include "PCF85063.h"
#include "SD_MMC.h"
#include "Wireless.h"
#include "TCA9554PWR.h"
//#include "lv_example_get_started.h"
#include "LVGL_Driver.h"
#include "BAT_Driver.h"
#include "PCM5101.h"
#include "main_ui.h"

#define BUTTON_PIN 0

static const char *TAG = "MAIN";

const float BATT_MAX_VOLTS = 4.2;
const float BATT_MIN_VOLTS = 3.2;
const int LONG_BTN_PRESS_DURATION=2000000;


bool m_backlight_on=true;
static void toggle_backlight(){
    m_backlight_on=!m_backlight_on;
    
    Set_Backlight(m_backlight_on? 60 :0);
}


void Driver_Loop(void *parameter)
{
    ESP_LOGI(TAG,"In driver loop");
    Wireless_Init();
    //WIFI_CONNECT("zosephina","eatspoop");
    int last_button_state=1;
    int prev_battery_percentage=0;
    int btn_press_start=0;
    while(1)
    {
        ESP_LOGI(TAG,"In driver loop loop");
        PCF85063_Loop();
        
        
        int level = gpio_get_level(BUTTON_PIN);
        if(level != last_button_state ){
            if (level == 0) {
                btn_press_start=esp_timer_get_time();
            } else {
                int btn_press_duration=esp_timer_get_time()-btn_press_start;
                if (btn_press_duration > LONG_BTN_PRESS_DURATION){
                    ESP_LOGI(TAG,"Long button Press duration %i!",btn_press_duration);
                }else{
                    ESP_LOGI(TAG,"Regular button Press duration %i!",btn_press_duration);
                }
                toggle_backlight();
                
            }
            last_button_state = level;
        }
        float bat_voltage = BAT_Get_Volts();
        int battery_percentage = round(((bat_voltage - BATT_MIN_VOLTS) / (BATT_MAX_VOLTS - BATT_MIN_VOLTS)) * 20.0)*5;
        if (battery_percentage >100 ){
            battery_percentage = 100;
        }else if (battery_percentage < 0 ) {
            battery_percentage = 0;
        }

        if(prev_battery_percentage != battery_percentage){
            ESP_LOGI(TAG,"prev_battery_percentage is %i",battery_percentage);
        }
        prev_battery_percentage=battery_percentage;
        
        ESP_LOGI(TAG,"Done driver loop loop");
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
    
    // Configure GPIO
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << BUTTON_PIN), // Select GPIO 0
        .mode = GPIO_MODE_INPUT,               // Set as input
        .pull_up_en = GPIO_PULLUP_ENABLE,     // Enable internal pull-up
        .pull_down_en = GPIO_PULLDOWN_DISABLE, // Disable pull-down
        .intr_type = GPIO_INTR_DISABLE        // Disable interrupts
    };

    gpio_config(&io_conf);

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
        ESP_LOGI(TAG,"Setting task delay");
        // raise the task priority of LVGL and/or reduce the handler period can improve the performance
        vTaskDelay(pdMS_TO_TICKS(10));
        // The task running lv_timer_handler should have lower priority than that running `lv_tick_inc`
        ESP_LOGI(TAG,"Calling timer handler");
        lv_timer_handler();
    }
}






