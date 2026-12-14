#include <stdio.h>

#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_err.h"
#include "esp_log.h"
#include "notes.h"
#include "pwm.h"
// #include "sine.h"

static const char *TAG = "main";
static constexpr uint32_t TICK_MS = 50;
static constexpr uint32_t DUTY_CYCLE = 50;

struct Note
{
    uint32_t frequency_hz;
    uint32_t duration_ms;
};

static constexpr Note melody[] = { // Jingle Bells
    {NOTE_E4, 250},
    {NOTE_PAUSE, 50},
    {NOTE_E4, 250},
    {NOTE_PAUSE, 50},
    {NOTE_E4, 500},
    {NOTE_PAUSE, 100},

    {NOTE_E4, 250},
    {NOTE_PAUSE, 50},
    {NOTE_E4, 250},
    {NOTE_PAUSE, 50},
    {NOTE_E4, 500},
    {NOTE_PAUSE, 100},

    {NOTE_E4, 250},
    {NOTE_G4, 250},
    {NOTE_C4, 250},
    {NOTE_D4, 250},
    {NOTE_E4, 1000},
    {NOTE_PAUSE, 500}
};

struct PlayerState
{
    size_t note_index;
    uint32_t elapsed_ms;
    bool playing;
    pwm_t *pwm;
};

static void player_timer_callback(void *arg)
{
    PlayerState *player = static_cast<PlayerState *>(arg);
    if (player == nullptr)
    {
        return;
    }
    if (player->playing)
    {
        player->elapsed_ms += TICK_MS;
        if (player->elapsed_ms >= melody[player->note_index].duration_ms)
        {
            player->note_index = (player->note_index + 1) % (sizeof(melody) / sizeof(melody[0]));
            player->elapsed_ms = 0;
            if (melody[player->note_index].frequency_hz == NOTE_PAUSE)
            {
                pwm_set_percent(player->pwm, 0);
            }
            else
            {
                pwm_set_frequency(player->pwm, melody[player->note_index].frequency_hz);
                pwm_set_percent(player->pwm, DUTY_CYCLE);
            }
        }
    }
}

extern "C" void app_main(void)
{

    // 1. Конфігурація PWM для бузера/динаміка
    static pwm_t buzzer_pwm = {};
    static pwm_config_t buzzer_cfg = {
        .gpio = GPIO_NUM_15,
        .channel = LEDC_CHANNEL_0,
        .timer = LEDC_TIMER_0,
        .frequency_hz = 440,
        .resolution = LEDC_TIMER_12_BIT,
        .duty = 0,
        .inverted = false};

    esp_err_t ret = pwm_init(&buzzer_pwm, &buzzer_cfg);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "pwm_init failed: %s", esp_err_to_name(ret));
        return;
    }

    static PlayerState player = {0, 0, true, &buzzer_pwm};
    if (melody[player.note_index].frequency_hz == NOTE_PAUSE)
    {
        pwm_set_percent(player.pwm, 0);
    }
    else
    {
        pwm_set_frequency(player.pwm, melody[player.note_index].frequency_hz);
        pwm_set_percent(player.pwm, DUTY_CYCLE);
    }

    esp_timer_create_args_t timer_args = {};
    timer_args.callback = player_timer_callback;
    timer_args.arg = &player;
    timer_args.dispatch_method = ESP_TIMER_TASK;
    timer_args.name = "player";

    esp_timer_handle_t player_timer;
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &player_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(player_timer, TICK_MS * 1000));

}
