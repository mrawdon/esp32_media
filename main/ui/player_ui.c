#include "player_ui.h"
#include "play_state.h"



bool isPlaying = false;
int trackNumber = 0;

// Timer for UI updates
static char timeDisplayBuffer[30];
static lv_timer_t *ui_update_timer = NULL;
static lv_timer_t *next_track_timer = NULL;
// Last update time for UI refresh optimization
long elapsed = 0;
static const char *TAG = "PLAYER_UI";

#define STATE_SAVE_INTERVAL_MS 60000
static uint32_t last_state_save = 0;

static bool track_valid(){
    return tracks != NULL && trackNumber >= 0 && trackNumber < num_tracks;
}

// Write the current track and position to the SD card state file
static void save_position(){
    if(!track_valid()){
        return;
    }
    play_state_save(selected_album->artistId, selected_album->id, tracks[trackNumber].file, (uint32_t)elapsed);
    last_state_save = lv_tick_get();
}

void play_track(){
    ESP_LOGI(TAG, "play_track %d / %d",trackNumber, num_tracks);
    if(trackNumber < 0){
        Music_pause();
        isPlaying = false;
        elapsed = 0;
    }else if(trackNumber < num_tracks){
        isPlaying = true;
        // pick up where this track was left off, if it was played before
        elapsed = play_state_get_position(tracks[trackNumber].file);
        if(elapsed >= tracks[trackNumber].duration){
            elapsed = 0;
        }
        ESP_LOGI(TAG, "Starting track %s at %ld ms",tracks[trackNumber].file, elapsed);
        Play_Music_At("/sdcard/audio_files",tracks[trackNumber].file, (uint32_t)elapsed, (uint32_t)tracks[trackNumber].duration);
        save_position();
    }else{
        isPlaying = false;
    }
}

// Save where we are, then switch to another track
static void change_track(int delta){
    if(isPlaying){
        save_position();
    }
    trackNumber += delta;
    play_track();
}

void UI_PlayPauseButtonCallback(lv_event_t *e) {
    // Toggle playback - only plays when explicitly pressed
    if(isPlaying){
        Music_pause();
        save_position();
    }else{
        Music_resume();
    }
    
    isPlaying=!isPlaying;
    
    // Update button state
    lv_obj_add_state(ui_Button_PlayPause, isPlaying ? LV_STATE_CHECKED : 0);
}

void UI_NextButtonCallback(lv_event_t *e) {
    change_track(1);
}

void UI_PreviousButtonCallback(lv_event_t *e) {
    change_track(-1);
}

void UI_VolumeCallback(lv_event_t *e) {
    lv_obj_t *vol_slider = lv_event_get_target(e);
    int value = (int)lv_slider_get_value(vol_slider);

    
    Volume_adjustment(value);
}



void setup_events(){

    // Play/Pause button
    lv_obj_add_event_cb(ui_Button_PlayPause, UI_PlayPauseButtonCallback, LV_EVENT_CLICKED, NULL);
    
    // Next button
    lv_obj_add_event_cb(ui_Button_Next, UI_NextButtonCallback, LV_EVENT_CLICKED, NULL);
    
    // Previous button
    lv_obj_add_event_cb(ui_Button_Previous, UI_PreviousButtonCallback, LV_EVENT_CLICKED, NULL);
    
    // Volume arc control
    lv_obj_add_event_cb(ui_volume_slider, UI_VolumeCallback, LV_EVENT_VALUE_CHANGED, NULL);
    
    
}

void check_next_track(){
    //audio_player_state_t  audio_state = audio_player_get_state();
    if(isPlaying){
        if(Music_Next_Flag){
            Music_Next_Flag = 0;
            // finished: next time this track is chosen it starts from the beginning
            if(track_valid()){
                play_state_clear(tracks[trackNumber].file);
            }
            trackNumber++;
    
            play_track();
        }                 
    }
    
}


void UIController_UpdateTimeDisplay() {
    if(tracks == NULL){
        return;
    }
    int total=0;
    int elapsed_second=elapsed/1000;
    for(int i =0; i < num_tracks; i++){
        if(i < trackNumber){
            elapsed_second+=(tracks[i].duration/1000);
        }
        total+=tracks[i].duration/1000;
    }
    
    int elapsed_percent= (int)(((float)elapsed_second/total) * 100);
    
    ESP_LOGI(TAG, "Elapsed %d %d",elapsed_second, total);
    // Just show minutes and seconds
    snprintf(timeDisplayBuffer, sizeof(timeDisplayBuffer), "%02d:%02d - %02d:%02d", 
            (elapsed_second / 60),elapsed_second % 60, total / 60, total % 60);

    ESP_LOGI(TAG, "Elapsed str %s",timeDisplayBuffer);
    ESP_LOGI(TAG, "Elapsed elapsed_percent %d",elapsed_percent);
    // Update the label
    lv_label_set_text(ui_Label_Time, timeDisplayBuffer);

    
    lv_bar_set_value(ui_Bar1, elapsed_percent, LV_ANIM_OFF);
    
}


void update_ui(){
    // Update time display every 1 second
    
    UIController_UpdateTimeDisplay();
    
    // Update play/pause button state
    lv_obj_add_state(ui_Button_PlayPause, isPlaying? LV_STATE_CHECKED : 0);
}


static void ui_timer_callback(lv_timer_t *timer) {
    if(isPlaying){
        //super hacky
        elapsed+=timer->period;
        if(lv_tick_elaps(last_state_save) >= STATE_SAVE_INTERVAL_MS){
            save_position();
        }
    }
    
    check_next_track();
    update_ui();
}

lv_event_cb_t * exit_cb = NULL;



static void exit_player(lv_event_t * e){
    Music_pause();
    if(isPlaying){
        save_position();
    }
    // leaving the player on purpose: keep the position, but don't auto-resume at startup
    play_state_clear_last();
    isPlaying = false;
    trackNumber=0;

    lv_timer_pause(ui_update_timer);
    lv_timer_pause(next_track_timer);
    
    album_cleared();
}


int DEFAULT_VOLUME=10;
void start_player(){
    
    
    ui_init();
    
    


    if(selected_album != NULL){
        /*lv_obj_t * img = lv_img_create(ui_Bottom);
        lv_obj_set_size(img, 360, 360);
        lv_obj_set_align(img,LV_ALIGN_CENTER);
        lv_img_set_src(img, get_image_resource(selected_album->thumb_id));
        lv_obj_clear_flag( ui_Bottom, LV_OBJ_FLAG_SCROLLABLE);*/

        lv_obj_t *  album_label = lv_label_create(ui_Bottom);
        
        lv_label_set_text(album_label, selected_album->title);
        lv_obj_center(album_label);

        

    }
    static lv_style_t btn_style;
    lv_style_init(&btn_style);
    lv_style_set_bg_color(&btn_style, lv_palette_main(LV_PALETTE_GREY));

    static lv_style_t label_style;
    lv_style_init(&label_style);
    lv_style_set_text_font(&label_style, &lv_font_montserrat_20 );

    
    lv_obj_t * btn = lv_btn_create(lv_scr_act());
    lv_obj_add_style(btn, &btn_style, 0);
    lv_obj_add_event_cb(btn, exit_player, LV_EVENT_CLICKED, NULL);
    lv_obj_set_size(btn,71,71);
    lv_obj_align(btn, LV_ALIGN_CENTER, 0, -130);
    lv_obj_set_style_radius(btn, 35, LV_PART_MAIN| LV_STATE_DEFAULT);

   
    lv_obj_t *  label = lv_label_create(btn);
    lv_obj_add_style(label, &label_style, 0);
    lv_label_set_text(label, LV_SYMBOL_NEW_LINE);
    lv_obj_center(label);



    lv_slider_set_value(ui_volume_slider, DEFAULT_VOLUME, false);
    Volume_adjustment(DEFAULT_VOLUME );

    setup_events();
    if(ui_update_timer == NULL && next_track_timer == NULL){
        ui_update_timer = lv_timer_create(ui_timer_callback, 500, NULL);
        next_track_timer = lv_timer_create(check_next_track, 100, NULL);
    }else{
        lv_timer_resume(ui_update_timer);
        lv_timer_resume(next_track_timer);
    }


  
    


    
    

    // start on the album's most recently played track (play_track resumes its position)
    trackNumber = 0;
    const char *resume_file = selected_album ? play_state_get_album_track(selected_album->id) : NULL;
    for(int i = 0; resume_file != NULL && i < num_tracks; i++){
        if(strcmp(tracks[i].file, resume_file) == 0){
            trackNumber = i;
            break;
        }
    }

    play_track();

    update_ui();

}
