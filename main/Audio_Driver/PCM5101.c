#include "PCM5101.h"

static const char *TAG = "AUDIO PCM5101"; 

static i2s_chan_handle_t i2s_tx_chan; 
static i2s_chan_handle_t i2s_rx_chan; 

uint8_t Volume = Volume_MAX - 2;
bool Music_Next_Flag = 0;
// static esp_err_t bsp_i2s_write(void *audio_buffer, size_t len, size_t *bytes_written, uint32_t timeout_ms) {                     // I2S Write Init
//     return i2s_channel_write(i2s_tx_chan, (char *)audio_buffer, len, bytes_written, timeout_ms);
// }
// The PCM5101 stays silent at low sample rates (e.g. 22.05 kHz) on this board,
// so audio below 44.1 kHz is upsampled by repeating each frame `upsample_factor` times.
static uint32_t upsample_factor = 1;
static uint32_t frame_channels = 2;

static esp_err_t bsp_i2s_write(void *audio_buffer, size_t len, size_t *bytes_written, uint32_t timeout_ms) {
    int16_t *samples = (int16_t *)audio_buffer;
    size_t sample_count = len / sizeof(int16_t);

    // Calculate the volume scaling factor to convert the volume level from 0-100 to the 0.0-1.0 range
    float volume_factor = Volume / 100.0f;


    for (size_t i = 0; i < sample_count; i++) {
        samples[i] = (int16_t)(samples[i] * volume_factor);
    }

    if (upsample_factor <= 1) {
        return i2s_channel_write(i2s_tx_chan, (char *)audio_buffer, len, bytes_written, timeout_ms);
    }

    static int16_t out[1024];
    const size_t ch = frame_channels;
    const size_t frames = sample_count / ch;
    const size_t frames_per_chunk = (sizeof(out) / sizeof(out[0])) / (ch * upsample_factor);
    esp_err_t ret = ESP_OK;

    for (size_t f = 0; f < frames && ret == ESP_OK; f += frames_per_chunk) {
        size_t n = (frames - f < frames_per_chunk) ? (frames - f) : frames_per_chunk;
        size_t o = 0;
        for (size_t k = 0; k < n; k++) {
            const int16_t *frame = &samples[(f + k) * ch];
            for (uint32_t r = 0; r < upsample_factor; r++) {
                for (size_t c = 0; c < ch; c++) {
                    out[o++] = frame[c];
                }
            }
        }
        size_t written = 0;
        ret = i2s_channel_write(i2s_tx_chan, (char *)out, o * sizeof(int16_t), &written, timeout_ms);
    }

    // report the caller's byte count so the player doesn't flag a short write
    if (bytes_written) {
        *bytes_written = (ret == ESP_OK) ? len : 0;
    }
    return ret;
}
static esp_err_t bsp_i2s_reconfig_clk(uint32_t rate, uint32_t bits_cfg, i2s_slot_mode_t ch) {                                   // I2S Init
    esp_err_t ret = ESP_OK;

    upsample_factor = 1;
    if (bits_cfg == 16 && rate > 0 && rate < 44100) {
        upsample_factor = (44100 + rate - 1) / rate;   // 22050->x2, 16000->x3, 11025->x4, 8000->x6
    }
    frame_channels = (ch == I2S_SLOT_MODE_MONO) ? 1 : 2;
    ESP_LOGI(TAG, "source %lu Hz, upsample x%lu -> I2S %lu Hz",
             (unsigned long)rate, (unsigned long)upsample_factor, (unsigned long)(rate * upsample_factor));

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(rate * upsample_factor),
        .slot_cfg = I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG((i2s_data_bit_width_t)bits_cfg, ch),
        .gpio_cfg = BSP_I2S_GPIO_CFG,
    };
    ret |= i2s_channel_disable(i2s_tx_chan);
    ret |= i2s_channel_reconfig_std_clock(i2s_tx_chan, &std_cfg.clk_cfg);
    ret |= i2s_channel_reconfig_std_slot(i2s_tx_chan, &std_cfg.slot_cfg);
    ret |= i2s_channel_enable(i2s_tx_chan); 
    return ret; 
}

static esp_err_t audio_mute_function(AUDIO_PLAYER_MUTE_SETTING setting) {                                                       // audio mute function
    ESP_LOGI(TAG, "mute setting %d", setting); 
    return ESP_OK; 
}

static esp_err_t bsp_audio_init(const i2s_std_config_t *i2s_config, i2s_chan_handle_t *tx_channel, i2s_chan_handle_t *rx_channel) {     // Audio Init
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(CONFIG_BSP_I2S_NUM, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true; 
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, tx_channel, rx_channel)); 
    const i2s_std_config_t std_cfg_default = BSP_I2S_DUPLEX_MONO_CFG(22050); 
    const i2s_std_config_t *p_i2s_cfg = (i2s_config != NULL) ? i2s_config : &std_cfg_default; 
    if (tx_channel) {
        ESP_ERROR_CHECK(i2s_channel_init_std_mode(*tx_channel, p_i2s_cfg));
        ESP_ERROR_CHECK(i2s_channel_enable(*tx_channel)); 
    }
    if (rx_channel) {
        ESP_ERROR_CHECK(i2s_channel_init_std_mode(*rx_channel, p_i2s_cfg)); 
        ESP_ERROR_CHECK(i2s_channel_enable(*rx_channel));
    }
    return ESP_OK; 
}

static FILE * Music_File = NULL;
static audio_player_callback_event_t expected_event; 
static QueueHandle_t event_queue; 
static audio_player_callback_event_t event; 

static void audio_player_callback(audio_player_cb_ctx_t *ctx) {
    if (ctx->audio_event == AUDIO_PLAYER_CALLBACK_EVENT_IDLE) {
        ESP_LOGI(TAG, "Playback finished");
        Music_Next_Flag = 1;
    }
    if (ctx->audio_event == expected_event) {
        xQueueSend(event_queue, &(ctx->audio_event), 0);
    }
}

void Audio_Init(void) 
{
    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(44100),
        .slot_cfg = I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = BSP_I2S_GPIO_CFG,
    };
    esp_err_t ret = bsp_audio_init(&std_cfg, &i2s_tx_chan, &i2s_rx_chan);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize audio: %s", esp_err_to_name(ret));
        return;
    }
    audio_player_config_t config = { 
        .mute_fn = audio_mute_function,
        .write_fn = bsp_i2s_write,
        .clk_set_fn = bsp_i2s_reconfig_clk,
        .priority = 3,
        .coreID = 1 
    };
    ret = audio_player_new(config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create audio player: %s", esp_err_to_name(ret));
        return;
    }
    event_queue = xQueueCreate(1, sizeof(audio_player_callback_event_t));
    if (!event_queue) {
        ESP_LOGE(TAG, "Failed to create event queue");
        return;
    }
    ret = audio_player_callback_register(audio_player_callback, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register callback: %s", esp_err_to_name(ret));
        return;
    }
    if (audio_player_get_state() != AUDIO_PLAYER_STATE_IDLE) {
        ESP_LOGE(TAG, "Expected state to be IDLE");                 // The player is not idle
        return;
    }
}
// Size of a leading ID3v2 tag (0 if none), so seeking skips the tag and lands in audio data.
static long id3v2_size(FILE *fp)
{
    uint8_t h[10];
    long size = 0;
    fseek(fp, 0, SEEK_SET);
    if (fread(h, 1, sizeof(h), fp) == sizeof(h) && h[0] == 'I' && h[1] == 'D' && h[2] == '3') {
        size = 10 + (((long)(h[6] & 0x7F) << 21) | ((long)(h[7] & 0x7F) << 14) |
                     ((long)(h[8] & 0x7F) << 7) | (long)(h[9] & 0x7F));
        if (h[5] & 0x10) {
            size += 10;     // footer present
        }
    }
    fseek(fp, 0, SEEK_SET);
    return size;
}

void Play_Music(const char* directory, const char* fileName)
{
    Play_Music_At(directory, fileName, 0, 0);
}

void Play_Music_At(const char* directory, const char* fileName, uint32_t start_ms, uint32_t duration_ms)
{  
    Music_pause();
    char filePath[300];
    if (strcmp(directory, "/") == 0) {                                               
        snprintf(filePath, sizeof(filePath), "%s%s", directory, fileName);   
    } else {                                                            
        snprintf(filePath, sizeof(filePath), "%s/%s", directory, fileName);
    }
    Music_File = Open_File(filePath);
    if (!Music_File) {
        ESP_LOGE(TAG, "Failed to open MP3 file: %s", filePath);
        return;
    }

    // Map the start time to a byte offset. Exact for constant bitrate files, close for VBR.
    long offset = 0;
    if (start_ms > 0 && duration_ms > 0 && start_ms < duration_ms) {
        long audio_start = id3v2_size(Music_File);
        fseek(Music_File, 0, SEEK_END);
        long file_size = ftell(Music_File);
        fseek(Music_File, 0, SEEK_SET);
        if (file_size > audio_start) {
            offset = audio_start + (long)(((uint64_t)(file_size - audio_start) * start_ms) / duration_ms);
        }
        ESP_LOGI(TAG, "Resuming %s at %lu ms (byte %ld of %ld)", fileName, (unsigned long)start_ms, offset, file_size);
    }

    expected_event = AUDIO_PLAYER_CALLBACK_EVENT_PLAYING;
    esp_err_t ret = audio_player_play_at(Music_File, offset);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to play audio: %s", esp_err_to_name(ret));
        fclose(Music_File);
        return;
    }
    if (xQueueReceive(event_queue, &event, pdMS_TO_TICKS(100)) != pdPASS) {
        ESP_LOGE(TAG, "Failed to receive playing event");
        return;
    }
    if (audio_player_get_state() != AUDIO_PLAYER_STATE_PLAYING) {
        ESP_LOGE(TAG, "Expected state to be PLAYING");
        return;
    }
}
void Music_resume(void)
{
    if (audio_player_get_state() != AUDIO_PLAYER_STATE_PLAYING){
        expected_event = AUDIO_PLAYER_CALLBACK_EVENT_PLAYING;
        esp_err_t ret = audio_player_resume();
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to resume audio: %s", esp_err_to_name(ret));
            fclose(Music_File);
            return;
        }
        if (xQueueReceive(event_queue, &event, pdMS_TO_TICKS(100)) != pdPASS) {
            ESP_LOGE(TAG, "Failed to receive playing event after resume");
            fclose(Music_File);
            return;
        }
        if (audio_player_get_state() != AUDIO_PLAYER_STATE_PLAYING) {
            ESP_LOGE(TAG, "Expected state to be RESUME");
            fclose(Music_File);
            return;
        }
    }
}
void Music_pause(void) 
{
    if (audio_player_get_state() == AUDIO_PLAYER_STATE_PLAYING){
        expected_event = AUDIO_PLAYER_CALLBACK_EVENT_PAUSE;
        esp_err_t ret = audio_player_pause();
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to pause audio: %s", esp_err_to_name(ret));
            fclose(Music_File);
            return;
        }
        if (xQueueReceive(event_queue, &event, pdMS_TO_TICKS(100)) != pdPASS) {
            ESP_LOGE(TAG, "Failed to receive pause event");
            fclose(Music_File);
            return;
        }
        if (audio_player_get_state() != AUDIO_PLAYER_STATE_PAUSE) {
            ESP_LOGE(TAG, "Expected state to be PAUSE");
            fclose(Music_File);
            return;
        }
    }
}


void Volume_adjustment(uint8_t Vol) {
    if(Vol > Volume_MAX )
        printf("Audio : The volume value is incorrect. Please enter 0 to 21\r\n");
    else  
        Volume = Vol;
    ESP_LOGI(TAG, "Volume set to %d", Volume);
}
