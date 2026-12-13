#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "driver/gpio.h"

struct Config
{
    static constexpr gpio_num_t LED_OUT = GPIO_NUM_16;

    static constexpr adc_unit_t ADC_UNIT = ADC_UNIT_1;
    static constexpr adc_channel_t ADC_CHANNEL = ADC_CHANNEL_3; // GPIO4
    static constexpr adc_bitwidth_t ADC_BITWIDTH = ADC_BITWIDTH_DEFAULT;
    static constexpr adc_atten_t ADC_ATTENUATION = ADC_ATTEN_DB_12;

    static constexpr int ADC_AVERAGE_COUNT = 10;

    static constexpr int LED_ON_THRESHOLD_MV = 1800;
    static constexpr int LED_OFF_THRESHOLD_MV = 2000;

    static constexpr unsigned long MEASUREMENT_INTERVAL_MS = 100;
};

extern "C" void app_main()
{
    esp_err_t err = ESP_OK;

    adc_oneshot_unit_handle_t adc_handle;
    adc_oneshot_unit_init_cfg_t adc_unit_config = {};
    adc_unit_config.unit_id = Config::ADC_UNIT;

    err = adc_oneshot_new_unit(&adc_unit_config, &adc_handle);
    if (err != ESP_OK)
    {
        printf("Failed to initialize ADC, err = %d\n", err);
        return;
    }

    adc_oneshot_chan_cfg_t adc_channel_config = {};
    adc_channel_config.bitwidth = Config::ADC_BITWIDTH;
    adc_channel_config.atten = Config::ADC_ATTENUATION;

    err = adc_oneshot_config_channel(
        adc_handle, Config::ADC_CHANNEL, &adc_channel_config
    );

    if (err != ESP_OK)
    {
        printf("Failed to configure ADC channel, err = %d\n", err);
        return;
    }

    adc_cali_handle_t calibration_handle = nullptr;
    adc_cali_curve_fitting_config_t calibration_config = {};

    calibration_config.unit_id = Config::ADC_UNIT;
    calibration_config.chan = Config::ADC_CHANNEL;
    calibration_config.atten = Config::ADC_ATTENUATION;
    calibration_config.bitwidth = Config::ADC_BITWIDTH;

    adc_cali_create_scheme_curve_fitting(
        &calibration_config, &calibration_handle
    );

    gpio_config_t gpio_led_conf = {};
    gpio_led_conf.pin_bit_mask = 1ULL << Config::LED_OUT;
    gpio_led_conf.mode = GPIO_MODE_OUTPUT;
    gpio_led_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    gpio_led_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    gpio_led_conf.intr_type = GPIO_INTR_DISABLE;

    gpio_config(&gpio_led_conf);
    gpio_set_level(Config::LED_OUT, 0);

    while (1)
    {
        static bool led_state = false;

        int adc_raw = 0;
        int voltage_mv = 0;

        err = adc_oneshot_read(
            adc_handle, Config::ADC_CHANNEL, &adc_raw
        );

        if (err == ESP_OK)
        {
            adc_cali_raw_to_voltage(
                calibration_handle, adc_raw, &voltage_mv
            );

            // Simple Moving Average
            static int measurements[Config::ADC_AVERAGE_COUNT] = {};
            static int index = 0;
            static int count = 0;
            static int sum = 0;

            sum -= measurements[index];
            measurements[index] = voltage_mv;
            sum += measurements[index];

            index = (index + 1) % Config::ADC_AVERAGE_COUNT;

            if (count < Config::ADC_AVERAGE_COUNT)
                count++;

            int average = sum / count;

            // Hysteresis
            if (average > Config::LED_OFF_THRESHOLD_MV)
                led_state = false;
            else if (average < Config::LED_ON_THRESHOLD_MV)
                led_state = true;

            printf(
                "ADC GPIO4: raw=%d, voltage=%d mV, average=%d mV, LED=%s\n",
                adc_raw,
                voltage_mv,
                average,
                led_state ? "ON" : "OFF"
            );
        }
        else
        {
            printf("Failed to read ADC, err = %d\n", err);
        }

        gpio_set_level(Config::LED_OUT, led_state);

        vTaskDelay(pdMS_TO_TICKS(Config::MEASUREMENT_INTERVAL_MS));
    }
}