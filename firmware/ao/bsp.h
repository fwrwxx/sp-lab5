#ifndef BSP_H
#define BSP_H

#include <stdint.h>
#include "main.h"

void BSP_init(void);
void uart_puts(const char *s);
void uart_put_u32(uint32_t v);
void uart_put_i32(int32_t v);

/* Probe-піни для логічного аналізатора Wokwi */
#define PROBE_IMU_ON()   HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8,  GPIO_PIN_SET)
#define PROBE_IMU_OFF()  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8,  GPIO_PIN_RESET)
#define PROBE_LONG_ON()  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_9,  GPIO_PIN_SET)
#define PROBE_LONG_OFF() HAL_GPIO_WritePin(GPIOA, GPIO_PIN_9,  GPIO_PIN_RESET)
#define PROBE_BTN_ON()   HAL_GPIO_WritePin(GPIOA, GPIO_PIN_10, GPIO_PIN_SET)
#define PROBE_BTN_OFF()  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_10, GPIO_PIN_RESET)

#endif /* BSP_H */
