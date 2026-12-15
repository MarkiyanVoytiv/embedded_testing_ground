#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "uart.h"
#include "driver/gpio.h"

static const char *TAG = "app";
#define LED_PIN GPIO_NUM_9
#define BUTTON_PIN GPIO_NUM_4

extern "C" void app_main()
{
    gpio_set_direction(LED_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_PIN, 0);

    gpio_set_direction(BUTTON_PIN, GPIO_MODE_INPUT);
    gpio_set_pull_mode(BUTTON_PIN, GPIO_PULLUP_ONLY);

    const esp_err_t init_err = uart_init();
    if (init_err != ESP_OK)
    {
        ESP_LOGE(TAG, "UART initialization failed: %s", esp_err_to_name(init_err));
        return;
    }

    ESP_LOGI(TAG, "UART LED control application started");

    uint8_t received_byte;

    bool led_state = false;
    int previous_button_state = 1;
    int stable_button_state = 1;

    TickType_t last_button_change = 0;
    const uint8_t transmit_byte = 0x01;
    const TickType_t debounce_interval = pdMS_TO_TICKS(30);

    while (1)
    {
        const esp_err_t receive_err = uart_receive(&received_byte, 1, 0);
        int current_button_state = gpio_get_level(BUTTON_PIN);

        if (current_button_state != previous_button_state)
        {
            last_button_change = xTaskGetTickCount();
            previous_button_state = current_button_state;
        }

        if (current_button_state != stable_button_state && (xTaskGetTickCount() - last_button_change) >= debounce_interval)
        {
            stable_button_state = current_button_state;
            if (stable_button_state == 0)
            {
                const esp_err_t transmit_err = uart_transmit(&transmit_byte, 1);
                if (transmit_err != ESP_OK)
                {
                    ESP_LOGE(TAG, "UART transmit error: %s", esp_err_to_name(transmit_err));
                }
                else
                    ESP_LOGI(TAG, "UART transmit successful");
            }
        }

        if (receive_err == ESP_OK)
        {
            led_state = !led_state;
            gpio_set_level(LED_PIN, led_state);

            ESP_LOGI(TAG, "UART RX: 0x%02X \"%c\"",
                     (unsigned int)received_byte, (int)received_byte);
        }
        else if (receive_err != ESP_ERR_TIMEOUT)
        {
            ESP_LOGE(TAG, "UART receive error: %s", esp_err_to_name(receive_err));
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
