/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32c0xx_it.c
  * @brief   Interrupt Service Routines (Lab 5: QP/C on FreeRTOS)
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"
#include "stm32c0xx_it.h"
#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "qpc.h"
#include "signals.h"
#include "console.h"
#include "controller.h"
#include "app_tasks.h"

extern TIM_HandleTypeDef htim3;
extern TIM_HandleTypeDef htim14;
extern void perf_on_tim_overflow(void);

void NMI_Handler(void) { while (1) {} }
void HardFault_Handler(void) { while (1) {} }

void USART2_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;
    if (USART2->ISR & USART_ISR_RXNE_RXFNE) {
        uint8_t b = (uint8_t)(USART2->RDR & 0xFF);
        static char lineBuf[LINE_MAX_LEN];
        static uint8_t idx = 0;

        if (b == '\n' || b == '\r') {
            if (idx > 0) {
                LineEvt *e = (LineEvt *)0;
                Q_NEW_X_FROM_ISR(e, LineEvt, 0U, LINE_SIG);
                if (e) {
                    memcpy(e->line, lineBuf, idx);
                    e->line[idx] = '\0';
                    /* margin 0: при повній черзі/пулі — без Q_onError */
                    if (!QACTIVE_POST_X_FROM_ISR(AO_Console, &e->super,
                                                 0U, &woken, (void *)0)) {
                        QF_gcFromISR(&e->super);
                    }
                }
                idx = 0;
            }
        } else if (idx < LINE_MAX_LEN - 1) {
            lineBuf[idx++] = (char)b;
        }
    }
    portYIELD_FROM_ISR(woken);
}

void EXTI4_15_IRQHandler(void)
{
    HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_13);
}

void HAL_GPIO_EXTI_Falling_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == GPIO_PIN_13) {
        BaseType_t woken = pdFALSE;
        tasks_on_button_isr();
        static QEvt const buttonEvt = QEVT_INITIALIZER(BUTTON_SIG);
        (void)QACTIVE_POST_X_FROM_ISR(AO_Controller, &buttonEvt,
                                      0U, &woken, (void *)0);
        portYIELD_FROM_ISR(woken);
    }
}

void TIM3_IRQHandler(void) { HAL_TIM_IRQHandler(&htim3); }
void TIM14_IRQHandler(void) { HAL_TIM_IRQHandler(&htim14); }

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM14) HAL_IncTick();
    if (htim->Instance == TIM3)  perf_on_tim_overflow();
}
