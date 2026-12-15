#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "encoder.h"
#include "pwm.h"
#include "servo.h"

#define ENCODER_A_INPUT GPIO_NUM_17
#define ENCODER_B_INPUT GPIO_NUM_16
#define ENCODER_BUTTON_INPUT GPIO_NUM_15
#define SERVO_GPIO GPIO_NUM_18
#define ENCODER_DEBOUNCE_NS 1000
#define PULSES_PER_TICK 4
#define SERVO_STEP_DEGREES 5
#define SERVO_INITIAL_ANGLE 90



static const char *TAG = "Encoder";

extern "C" void app_main(void)
{
    encoder_ctx_t encoder;
    bool last_button_pressed = false;

    ESP_ERROR_CHECK(encoder_init(&encoder,
                                 ENCODER_A_INPUT,
                                 ENCODER_B_INPUT,
                                 ENCODER_BUTTON_INPUT,
                                 ENCODER_DEBOUNCE_NS));

    int32_t last_tick_pulses = 0;
    int32_t servo_angle = SERVO_INITIAL_ANGLE;

    // 1. Конфігурація PWM для SG90
    pwm_t servo_pwm = {};
    pwm_config_t servo_cfg = {
        .gpio = SERVO_GPIO,
        .channel = LEDC_CHANNEL_0,
        .timer = LEDC_TIMER_0,
        .frequency_hz = SERVO_FREQUENCY_HZ,
        .resolution = LEDC_TIMER_14_BIT,
        .duty = 0,
        .inverted = false
    };
    ESP_ERROR_CHECK(pwm_init(&servo_pwm, &servo_cfg));

    // 2. Ініціалізація сервомотора
    servo_t servo = {};
    ESP_ERROR_CHECK(servo_init(&servo, &servo_pwm));
    // Початкове положення сервомотора.
    ESP_ERROR_CHECK(servo_set_angle(&servo, SERVO_INITIAL_ANGLE));

    while (1)
    {
        int32_t pulses = 0;
        bool button_pressed = false;

        ESP_ERROR_CHECK(encoder_get_pulses(&encoder, &pulses));
        ESP_ERROR_CHECK(encoder_get_button(&encoder, &button_pressed));

        int32_t delta = pulses - last_tick_pulses;
        int32_t ticks = delta / PULSES_PER_TICK;

        const bool button_event_occurred = button_pressed != last_button_pressed;
        const bool tick_event_occurred = ticks != 0;

        if (tick_event_occurred)
        {
            servo_angle = servo_angle + (ticks * SERVO_STEP_DEGREES);
            if (servo_angle < SERVO_MIN_ANGLE)
                servo_angle = SERVO_MIN_ANGLE;
            if (servo_angle > SERVO_MAX_ANGLE)
                servo_angle = SERVO_MAX_ANGLE;
            ESP_ERROR_CHECK(servo_set_angle(&servo, servo_angle));
            ESP_LOGI(TAG, "Ticks: %ld | Servo Angle: %ld",
                     (long)ticks, (long)servo_angle);
            last_tick_pulses = last_tick_pulses + (ticks * PULSES_PER_TICK);
        }

        if (button_event_occurred)
        {
            ESP_LOGI(TAG, "Button event occurred: %d", button_pressed ? 1 : 0);
            last_button_pressed = button_pressed;
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
