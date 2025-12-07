/*
 * ESP32-S3-Korvo-2 Wake Word Detection Example
 * 
 * This example demonstrates wake word detection using ESP-ADF.
 * Wake word: "Hi ESP"
 */

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "freertos/timers.h"  // Required for xTimerHandle backward compatibility

#include "esp_log.h"

#include "audio_element.h"
#include "audio_idf_version.h"
#include "audio_mem.h"
#include "audio_pipeline.h"
#include "audio_recorder.h"
#include "board.h"
#include "filter_resample.h"
#include "i2s_stream.h"
#include "periph_adc_button.h"
#include "raw_stream.h"
#include "recorder_sr.h"
#include "es7210.h"

#include "model_path.h"

#define WAKENET_ENABLE      (true)
#define MULTINET_ENABLE     (false)  // Disable multinet for wake word only

#ifndef CODEC_ADC_SAMPLE_RATE
#define CODEC_ADC_SAMPLE_RATE    48000
#endif

#ifndef CODEC_ADC_BITS_PER_SAMPLE
#define CODEC_ADC_BITS_PER_SAMPLE  16
#endif

#ifndef CODEC_ADC_I2S_PORT
#define CODEC_ADC_I2S_PORT  (0)
#endif

static char *TAG = "wake_word_example";

static audio_rec_handle_t     recorder      = NULL;
static audio_element_handle_t raw_read      = NULL;

static esp_err_t rec_engine_cb(audio_rec_evt_t *event, void *user_data)
{
    if (AUDIO_REC_WAKEUP_START == event->type) {
        recorder_sr_wakeup_result_t *wakeup_result = event->event_data;

        ESP_LOGI(TAG, "Wake word 'Hi ESP' detected!");
        ESP_LOGI(TAG, "Volume: %f, Model index: %d, Word index: %d", 
                 wakeup_result->data_volume, 
                 wakeup_result->wakenet_model_index, 
                 wakeup_result->wake_word_index);
        
        // Add your wake word response here
        // For example: play a sound, turn on LED, etc.
        
    } else if (AUDIO_REC_WAKEUP_END == event->type) {
        ESP_LOGI(TAG, "Wake word detection ended");
    } else if (AUDIO_REC_VAD_START == event->type) {
        ESP_LOGI(TAG, "Voice activity detected");
    } else if (AUDIO_REC_VAD_END == event->type) {
        ESP_LOGI(TAG, "Voice activity ended");
    } else {
        ESP_LOGD(TAG, "Other event: %d", event->type);
    }
    return ESP_OK;
}

static int input_cb_for_afe(int16_t *buffer, int buf_sz, void *user_ctx, TickType_t ticks)
{
    return raw_stream_read(raw_read, (char *)buffer, buf_sz);
}

static void start_recorder()
{
    char *audio_sr_input_fmt = AUDIO_ADC_INPUT_CH_FORMAT;
    audio_element_handle_t i2s_stream_reader;
    audio_pipeline_handle_t pipeline;
    audio_pipeline_cfg_t pipeline_cfg = DEFAULT_AUDIO_PIPELINE_CONFIG();
    int bits_per_sample = 0;
    
    pipeline = audio_pipeline_init(&pipeline_cfg);
    if (NULL == pipeline) {
        ESP_LOGE(TAG, "Failed to initialize audio pipeline");
        return;
    }

#if (CONFIG_ESP32_S3_KORVO2_V3_BOARD == 1) && (CONFIG_AFE_MIC_NUM == 1)
    audio_sr_input_fmt = "RM";
    bits_per_sample = 16;
#else
    bits_per_sample = CODEC_ADC_BITS_PER_SAMPLE;
#endif

    i2s_stream_cfg_t i2s_cfg = I2S_STREAM_CFG_DEFAULT_WITH_PARA(
        CODEC_ADC_I2S_PORT, 48000, bits_per_sample, AUDIO_STREAM_READER);
    i2s_stream_reader = i2s_stream_init(&i2s_cfg);

    audio_element_handle_t filter = NULL;
    rsp_filter_cfg_t rsp_cfg = DEFAULT_RESAMPLE_FILTER_CONFIG();
    rsp_cfg.src_rate = 48000;
    rsp_cfg.dest_rate = 16000;
    
#if (CONFIG_ESP32_S3_KORVO2_V3_BOARD == 1) && (CONFIG_AFE_MIC_NUM == 2)
    rsp_cfg.mode = RESAMPLE_UNCROSS_MODE;
    rsp_cfg.src_ch = 4;
    rsp_cfg.dest_ch = 4;
    rsp_cfg.max_indata_bytes = 1024;
#endif
    filter = rsp_filter_init(&rsp_cfg);

    raw_stream_cfg_t raw_cfg = RAW_STREAM_CFG_DEFAULT();
    raw_cfg.type = AUDIO_STREAM_READER;
    raw_read = raw_stream_init(&raw_cfg);

    audio_pipeline_register(pipeline, i2s_stream_reader, "i2s");
    audio_pipeline_register(pipeline, raw_read, "raw");

    if (filter) {
        audio_pipeline_register(pipeline, filter, "filter");
        const char *link_tag[3] = {"i2s", "filter", "raw"};
        audio_pipeline_link(pipeline, &link_tag[0], 3);
    } else {
        const char *link_tag[2] = {"i2s", "raw"};
        audio_pipeline_link(pipeline, &link_tag[0], 2);
    }

    audio_pipeline_run(pipeline);
    ESP_LOGI(TAG, "Recorder pipeline started");

    // Configure recorder with speech recognition
    recorder_sr_cfg_t recorder_sr_cfg = DEFAULT_RECORDER_SR_CFG(
        audio_sr_input_fmt, "model", AFE_TYPE_SR, AFE_MODE_HIGH_PERF);
    recorder_sr_cfg.afe_cfg->memory_alloc_mode = AFE_MEMORY_ALLOC_MORE_PSRAM;
    recorder_sr_cfg.afe_cfg->wakenet_init = WAKENET_ENABLE;
    recorder_sr_cfg.afe_cfg->vad_mode = VAD_MODE_4;
    recorder_sr_cfg.multinet_init = MULTINET_ENABLE;
    recorder_sr_cfg.afe_cfg->aec_init = false;  // Hardware AEC disabled
    recorder_sr_cfg.afe_cfg->agc_mode = AFE_MN_PEAK_NO_AGC;

#if (CONFIG_ESP32_S3_KORVO2_V3_BOARD == 1) && (CONFIG_AFE_MIC_NUM == 1)
    recorder_sr_cfg.afe_cfg->pcm_config.mic_num = 1;
    recorder_sr_cfg.afe_cfg->pcm_config.ref_num = 1;
    recorder_sr_cfg.afe_cfg->pcm_config.total_ch_num = 2;
    recorder_sr_cfg.afe_cfg->wakenet_mode = DET_MODE_90;
#if defined(CONFIG_ESP32_S3_KORVO2_V3_BOARD)
    es7210_mic_select(ES7210_INPUT_MIC1 | ES7210_INPUT_MIC3);
#endif
#endif

    audio_rec_cfg_t cfg = AUDIO_RECORDER_DEFAULT_CFG();
    cfg.read = (recorder_data_read_t)&input_cb_for_afe;
    cfg.sr_handle = recorder_sr_create(&recorder_sr_cfg, &cfg.sr_iface);
    cfg.event_cb = rec_engine_cb;
    cfg.vad_off = 1000;
    recorder = audio_recorder_create(&cfg);
    
    if (recorder == NULL) {
        ESP_LOGE(TAG, "Failed to create recorder");
        return;
    }
    
    ESP_LOGI(TAG, "Recorder created successfully");
}

esp_err_t periph_callback(audio_event_iface_msg_t *event, void *context)
{
    ESP_LOGD(TAG, "Periph Event received: src_type:%x, source:%p cmd:%d, data:%p, data_len:%d",
        event->source_type, event->source, event->cmd, event->data, event->data_len);
    
    switch (event->source_type) {
        case PERIPH_ID_ADC_BTN:
            if (((int)event->data == get_input_rec_id()) && (event->cmd == PERIPH_ADC_BUTTON_PRESSED)) {
                audio_recorder_trigger_start(recorder);
                ESP_LOGI(TAG, "REC KEY PRESSED");
            } else if (((int)event->data == get_input_rec_id()) &&
                        (event->cmd == PERIPH_ADC_BUTTON_RELEASE || event->cmd == PERIPH_ADC_BUTTON_LONG_RELEASE)) {
                audio_recorder_trigger_stop(recorder);
                ESP_LOGI(TAG, "REC KEY RELEASE");
            }
            break;
        default:
            break;
    }
    return ESP_OK;
}

static void log_clear(void)
{
    esp_log_level_set("*", ESP_LOG_INFO);
    esp_log_level_set("AUDIO_THREAD", ESP_LOG_ERROR);
    esp_log_level_set("I2C_BUS", ESP_LOG_ERROR);
    esp_log_level_set("AUDIO_HAL", ESP_LOG_ERROR);
    esp_log_level_set("ESP_AUDIO_TASK", ESP_LOG_ERROR);
    esp_log_level_set("ESP_DECODER", ESP_LOG_ERROR);
    esp_log_level_set("I2S", ESP_LOG_ERROR);
    esp_log_level_set("AUDIO_FORGE", ESP_LOG_ERROR);
    esp_log_level_set("ESP_AUDIO_CTRL", ESP_LOG_ERROR);
    esp_log_level_set("AUDIO_PIPELINE", ESP_LOG_ERROR);
    esp_log_level_set("AUDIO_ELEMENT", ESP_LOG_ERROR);
    esp_log_level_set("TONE_PARTITION", ESP_LOG_ERROR);
    esp_log_level_set("TONE_STREAM", ESP_LOG_ERROR);
    esp_log_level_set("MP3_DECODER", ESP_LOG_ERROR);
    esp_log_level_set("I2S_STREAM", ESP_LOG_ERROR);
    esp_log_level_set("RSP_FILTER", ESP_LOG_ERROR);
    esp_log_level_set("AUDIO_EVT", ESP_LOG_ERROR);
}

void app_main(void)
{
    log_clear();

    ESP_LOGI(TAG, "ESP32-S3-Korvo-2 Wake Word Detection Example");
    ESP_LOGI(TAG, "Target wake phrase: Hi ESP");
    ESP_LOGI(TAG, "Waiting for wake word detection...");

    // Initialize peripherals
    esp_periph_config_t periph_cfg = DEFAULT_ESP_PERIPH_SET_CONFIG();
    periph_cfg.extern_stack = true;
    esp_periph_set_handle_t set = esp_periph_set_init(&periph_cfg);
    if (set != NULL) {
        esp_periph_set_register_callback(set, periph_callback, NULL);
    }

    // Initialize audio board
    audio_board_key_init(set);
    audio_board_init();
    
    // Start recorder with wake word detection
    start_recorder();

    ESP_LOGI(TAG, "Wake word detection started. Say the wake phrase to trigger detection.");
}

