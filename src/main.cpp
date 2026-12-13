#include <stdio.h>

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pwm.h"
#include "adc.h"

#define LED_OUT GPIO_NUM_8
#define MOTOR_OUT GPIO_NUM_16
#define ADC_IN_CHANNEL_1 ADC_CHANNEL_3 // GPIO4

extern "C" void app_main()
{
    pwm_t led_pwm = {};
    pwm_config_t led_cfg = {
        .gpio = LED_OUT,
        .channel = LEDC_CHANNEL_0,
        .timer = LEDC_TIMER_0,
        .frequency_hz = 1000,
        .resolution = LEDC_TIMER_12_BIT,
        .duty = 0,
        .inverted = false,
    };

    pwm_t motor_pwm = {};
    pwm_config_t motor_cfg = {
        .gpio = MOTOR_OUT,
        .channel = LEDC_CHANNEL_1,
        .timer = LEDC_TIMER_1,
        .frequency_hz = 1000,
        .resolution = LEDC_TIMER_12_BIT,
        .duty = 0,
        .inverted = false,
    };

    adc_oneshot_ctx_t adc_ctx = {};
    ESP_ERROR_CHECK(adc_oneshot_init(&adc_ctx,
                                     ADC_UNIT_1,
                                     ADC_RTC_CLK_SRC_DEFAULT,
                                     ADC_ULP_MODE_DISABLE));

    // Channel 1 configuration (GPIO4 on ESP32-S3)
    ESP_ERROR_CHECK(adc_oneshot_config(&adc_ctx,
                                       ADC_IN_CHANNEL_1,
                                       ADC_ATTEN_DB_12,
                                       ADC_BITWIDTH_12,
                                       false));

    ESP_ERROR_CHECK(pwm_init(&led_pwm, &led_cfg));
    ESP_ERROR_CHECK(pwm_init(&motor_pwm, &motor_cfg));

    while (1)
    {
        int raw_ch1 = 0;
        ESP_ERROR_CHECK(adc_oneshot_read_raw(&adc_ctx, ADC_IN_CHANNEL_1, &raw_ch1));
        ESP_ERROR_CHECK(pwm_set_duty(&led_pwm, (uint32_t)raw_ch1));
        ESP_ERROR_CHECK(pwm_set_duty(&motor_pwm, (uint32_t)raw_ch1));

        printf("ADC raw value: %d\n", raw_ch1);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
