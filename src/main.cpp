#include <stdio.h>
#include <algorithm>

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pwm.h"
#include "servo.h"
#include "adc.h"


#define SERVO_GPIO GPIO_NUM_15
#define SERVO_INITIAL_ANGLE 0

#define SERVO_MIN_ANGLE 0
#define SERVO_MAX_ANGLE 180
#define POT_ACTIVE_RANGE_MV 2155
#define POT_MAX_MV 3155

constexpr int POT_OFFSET_MV = (POT_MAX_MV - POT_ACTIVE_RANGE_MV)/2;

static const char *TAG = "main";

extern "C" void app_main(void)
{
    esp_err_t last_error = ESP_OK;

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

    esp_err_t ret = pwm_init(&servo_pwm, &servo_cfg);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "pwm_init failed: %s", esp_err_to_name(ret));
        return;
    }

    // 1.1. Ініціалізація ADC для потенціометра
    adc_oneshot_ctx_t adc = {};
    ESP_ERROR_CHECK(adc_oneshot_init(&adc, ADC_UNIT_1, ADC_RTC_CLK_SRC_DEFAULT, ADC_ULP_MODE_DISABLE));
    ESP_ERROR_CHECK(adc_oneshot_config(&adc, ADC_CHANNEL_3, ADC_ATTEN_DB_12, ADC_BITWIDTH_DEFAULT, true));

    // 2. Ініціалізація сервомотора
    servo_t servo = {};
    ret = servo_init(&servo, &servo_pwm);
    if (ret != ESP_OK)
    {
        last_error = ret;
        ESP_LOGE(TAG, "servo_init failed: %s", esp_err_to_name(ret));
        pwm_deinit(&servo_pwm);
    }
    else
    {
        // Початкове положення сервомотора.;
        ret = servo_set_angle(&servo, SERVO_INITIAL_ANGLE);
        if (ret != ESP_OK)
        {
            last_error = ret;
            ESP_LOGE(TAG, "servo_set_angle failed: %s", esp_err_to_name(ret));
        }
    }

    while (1)
    {
        int adc_val = 0;
        ESP_ERROR_CHECK(adc_oneshot_read_voltage(&adc, ADC_CHANNEL_3, &adc_val));
        int mapped_angle = ((adc_val - POT_OFFSET_MV) * SERVO_MAX_ANGLE) / POT_ACTIVE_RANGE_MV;
        mapped_angle = std::clamp(mapped_angle, SERVO_MIN_ANGLE, SERVO_MAX_ANGLE);
        printf("ADC value: %d, Mapped angle: %d\n", adc_val, mapped_angle);

        if (last_error != ESP_OK)
        {
            printf("Last init error: %s\n", esp_err_to_name(last_error));
        }
        else
        {
            ret = servo_set_angle(&servo, mapped_angle);
            if (ret != ESP_OK)
            {
                last_error = ret;
                ESP_LOGE(TAG, "servo_set_angle failed: %s", esp_err_to_name(ret));
            }
            else
            {
                printf("Servo angle: %d degrees\n", mapped_angle);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
