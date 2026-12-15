#include <stdint.h>
#include <stdio.h>
#include "main.h"
#include "uart/uart.h"

static UART_HandleTypeDef huart1;
#define BUTTON_PIN GPIO_PIN_0
#define LED_PIN GPIO_PIN_13

extern "C" void main_cpp()
{
    uint8_t received_byte = 0;
    int previous_button_state = 1;
    int stable_button_state = 1;
    uint32_t last_button_change = 0;
    uint8_t transmit_byte = 0x01;
    const uint32_t debounce_delay = 50; // 50 ms debounce delay

    HAL_StatusTypeDef status = UART_Init(&huart1, USART1, 115200);
    if (status != HAL_OK)
    {
        printf("[UART] USART1 initialization failed (status=%d)\n", (int)status);
        Error_Handler();
    }
    printf("[UART] USART1 initialized: 115200 baud, 8N1\n");

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = BUTTON_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    while (1)
    {

        status = UART_Receive(&huart1, &received_byte, 1, 10);

        int current_button_state = HAL_GPIO_ReadPin(GPIOA, BUTTON_PIN);
        if (current_button_state != previous_button_state)
        {
            last_button_change = HAL_GetTick();
            previous_button_state = current_button_state;
        }

        if (current_button_state != stable_button_state && HAL_GetTick() - last_button_change >= debounce_delay)
        {
            stable_button_state = current_button_state;
            if (stable_button_state == 0)
            {
                const HAL_StatusTypeDef transmit_err = UART_Transmit(&huart1, &transmit_byte, 1, 10);
                if (transmit_err != HAL_OK)
                {
                    printf("[UART] Transmit failed (err=%d)\n", (int)transmit_err);
                }else{
                    printf("[UART] Transmit succeeded\n");
                }

            }
        }


        if (status == HAL_OK)
        {

            HAL_GPIO_TogglePin(GPIOC, LED_PIN);

            printf("[UART] RX: 0x%02X - \"%c\"\n", received_byte, received_byte);

        }
        else if (status != HAL_TIMEOUT)
        {
            printf("[UART] Receive failed (status=%d)\r\n", (int)status);
            Error_Handler();
        }
    }
}
