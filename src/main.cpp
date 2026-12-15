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
#define BUZZER_GPIO GPIO_NUM_8

#define ENCODER_DEBOUNCE_NS 1000
#define BUTTON_LONG_PRESS_MS 1000
#define PULSES_PER_TICK 4
#define SERVO_SLOW_STEP_DEGREES 5
#define SERVO_STEP_DEGREES 10
#define SERVO_INITIAL_ANGLE 90
#define BUZZER_FREQUENCY_HZ 2000
#define BUZZER_DURATION_MS 100
#define BUZZER_DUTY_PERCENT 50

static const char *TAG = "Encoder";

extern "C" void app_main(void)
{
    encoder_ctx_t encoder;

    ESP_ERROR_CHECK(encoder_init(&encoder,
                                 ENCODER_A_INPUT,
                                 ENCODER_B_INPUT,
                                 ENCODER_BUTTON_INPUT,
                                 ENCODER_DEBOUNCE_NS));

    // 1. Конфігурація PWM для SG90
    pwm_t servo_pwm = {};
    pwm_config_t servo_cfg = {
        .gpio = SERVO_GPIO,
        .channel = LEDC_CHANNEL_0,
        .timer = LEDC_TIMER_0,
        .frequency_hz = SERVO_FREQUENCY_HZ,
        .resolution = LEDC_TIMER_14_BIT,
        .duty = 0,
        .inverted = false};
    ESP_ERROR_CHECK(pwm_init(&servo_pwm, &servo_cfg));

    // 2. Ініціалізація сервомотора
    servo_t servo = {};
    ESP_ERROR_CHECK(servo_init(&servo, &servo_pwm));
    // Початкове положення сервомотора.
    ESP_ERROR_CHECK(servo_set_angle(&servo, SERVO_INITIAL_ANGLE));

    // 1. Конфігурація PWM для бузера/динаміка
    pwm_t buzzer_pwm = {};
    pwm_config_t buzzer_cfg = {
        .gpio = BUZZER_GPIO,
        .channel = LEDC_CHANNEL_1,
        .timer = LEDC_TIMER_1,
        .frequency_hz = BUZZER_FREQUENCY_HZ,
        .resolution = LEDC_TIMER_12_BIT,
        .duty = 0,
        .inverted = false};

    ESP_ERROR_CHECK(pwm_init(&buzzer_pwm, &buzzer_cfg));

    bool last_button_pressed = false;
    TickType_t button_press_time = 0;
    bool long_press_handled = false;
    int32_t last_tick_pulses = 0;
    int32_t servo_angle = SERVO_INITIAL_ANGLE;
    int32_t step_degrees = SERVO_STEP_DEGREES;
    bool buzzer_active = false;
    TickType_t buzzer_start_time = 0;

    while (1)
    {
        int32_t pulses = 0;
        bool button_pressed = false;

        if (buzzer_active && (xTaskGetTickCount() - buzzer_start_time >= pdMS_TO_TICKS(BUZZER_DURATION_MS)))
        {
            ESP_ERROR_CHECK(pwm_set_percent(&buzzer_pwm, 0));
            buzzer_active = false;
        }

        ESP_ERROR_CHECK(encoder_get_pulses(&encoder, &pulses));
        ESP_ERROR_CHECK(encoder_get_button(&encoder, &button_pressed));

        int32_t delta = pulses - last_tick_pulses;
        int32_t ticks = delta / PULSES_PER_TICK;

        const bool button_event_occurred = button_pressed != last_button_pressed;
        const bool tick_event_occurred = ticks != 0;

        if (tick_event_occurred)
        {
            bool angle_out_of_range = false;
            servo_angle = servo_angle + (ticks * step_degrees);
            if (servo_angle < SERVO_MIN_ANGLE)
            {
                angle_out_of_range = true;
                servo_angle = SERVO_MIN_ANGLE;
            }
            if (servo_angle > SERVO_MAX_ANGLE)
            {
                angle_out_of_range = true;
                servo_angle = SERVO_MAX_ANGLE;
            }

            if (angle_out_of_range && !buzzer_active)
            {
                buzzer_active = true;
                ESP_ERROR_CHECK(pwm_set_percent(&buzzer_pwm, BUZZER_DUTY_PERCENT));
                buzzer_start_time = xTaskGetTickCount();
            }

            ESP_ERROR_CHECK(servo_set_angle(&servo, servo_angle));
            ESP_LOGI(TAG, "Ticks: %ld | Servo Angle: %ld",
                     (long)ticks, (long)servo_angle);
            last_tick_pulses = last_tick_pulses + (ticks * PULSES_PER_TICK);
        }

        if (button_event_occurred)
        {
            if (button_pressed)
            {
                button_press_time = xTaskGetTickCount();
                long_press_handled = false;
            }
            else
            {
                if (!long_press_handled)
                {
                    if (step_degrees == SERVO_STEP_DEGREES)
                        step_degrees = SERVO_SLOW_STEP_DEGREES;
                    else
                        step_degrees = SERVO_STEP_DEGREES;
                    ESP_LOGI(TAG, "Short press. Current servo step: %ld", step_degrees);
                }
            }
            last_button_pressed = button_pressed;
        }

        if (button_pressed && !long_press_handled && (xTaskGetTickCount() - button_press_time >= pdMS_TO_TICKS(BUTTON_LONG_PRESS_MS)))
        {
            long_press_handled = true;
            ESP_LOGI(TAG, "Long press. Centering servo");
            servo_angle = SERVO_INITIAL_ANGLE;
            ESP_ERROR_CHECK(servo_set_angle(&servo, servo_angle));
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
