
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "adc.h"
#include <cstdio>
#include <cmath>

#define ADC_IN_CHANNEL_1 ADC_CHANNEL_3 // GPIO4

static constexpr int MAX_RAW = 4095;
static constexpr int MAX_MV = 3100;

static const char *TAG = "MAIN";

extern "C" void app_main(void)
{
    // Oneshot context for ADC_UNIT_1
    adc_oneshot_ctx_t adc_ctx;
    ESP_ERROR_CHECK(adc_oneshot_init(&adc_ctx,
                                     ADC_UNIT_1,
                                     ADC_RTC_CLK_SRC_DEFAULT,
                                     ADC_ULP_MODE_DISABLE));

    // Channel 1 configuration (GPIO4 on ESP32-S3)
    ESP_ERROR_CHECK(adc_oneshot_config(&adc_ctx,
                                       ADC_IN_CHANNEL_1,
                                       ADC_ATTEN_DB_12,
                                       ADC_BITWIDTH_DEFAULT,
                                       true));

    if (adc_ctx.channels[0].cali_ctx.cali_handle == nullptr)
    {
        ESP_LOGE(TAG, "ADC calibration is not available");
        return;
    }

    printf(" RAW | U_manual(mV) | U_cali(mV) | Error(%%)\n");
    while (1)
    {
        // Channel 1 measurements
        int raw_ch1 = 0;
        int volt_ch1 = 0;
        ESP_ERROR_CHECK(adc_oneshot_read_raw(&adc_ctx, ADC_IN_CHANNEL_1, &raw_ch1));
        ESP_ERROR_CHECK(adc_raw_to_mv(
            &adc_ctx.channels[0].cali_ctx,
            raw_ch1,
            &volt_ch1));

        float manual_voltage = static_cast<float>(raw_ch1) * MAX_MV / MAX_RAW;

        if (volt_ch1 != 0)
        {
            float error_percent = std::abs((manual_voltage - volt_ch1) / volt_ch1) * 100.0f;
            printf("%4d | %12.1f | %10d | %8.2f\n",
                   raw_ch1, manual_voltage, volt_ch1, error_percent);
        }
        else
        {
            printf("%4d | %12.1f | %10d | %8s\n",
                   raw_ch1, manual_voltage, volt_ch1, "N/A");
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
