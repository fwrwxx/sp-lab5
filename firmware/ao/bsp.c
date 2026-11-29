#include "bsp.h"
#include "main.h"
#include "qpc.h"
#include "signals.h"
#include "sensor.h"
#include "controller.h"
#include "ao_bus.h"
#include "console.h"
#include "logger.h"
#include "capture.h"
#include "app_tasks.h"
#include "mpu6050.h"
#include "FreeRTOS.h"
#include "task.h"
#include <string.h>

Q_DEFINE_THIS_FILE

extern UART_HandleTypeDef huart2;
extern TIM_HandleTypeDef htim3;

/* ---------- UART TX (власник — Console; BSP лише низькорівневий вивід) ---------- */
void uart_puts(const char *s)
{
    if (!s) return;
    HAL_UART_Transmit(&huart2, (uint8_t *)s, (uint16_t)strlen(s), 100);
}

void uart_put_u32(uint32_t v)
{
    char buf[11];
    int i = 10;
    buf[10] = '\0';
    if (v == 0) {
        uart_puts("0");
        return;
    }
    while (v > 0 && i > 0) {
        buf[--i] = (char)('0' + (v % 10));
        v /= 10;
    }
    uart_puts(&buf[i]);
}

void uart_put_i32(int32_t v)
{
    if (v < 0) {
        uart_puts("-");
        uart_put_u32((uint32_t)(-v));
    } else {
        uart_put_u32((uint32_t)v);
    }
}

/* ---------- QP hooks ---------- */
void Q_onError(char const * const module, int_t const id)
{
    uart_puts("\r\nQ_onError ");
    if (module) uart_puts(module);
    uart_puts(" id=");
    uart_put_u32((uint32_t)id);
    uart_puts("\r\n");
    __disable_irq();
    for (;;) {}
}

void assert_failed(char const * const module, int_t const id)
{
    Q_onError(module, id);
}

void QF_onStartup(void)
{
    /* Пріоритети NVIC вже виставлені в main; увімкнути TIM3 для perf */
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
    __HAL_TIM_ENABLE_IT(&htim3, TIM_IT_UPDATE);

    uart_puts("BOOT QP/C+FreeRTOS\r\n");

    /* Запуск сенсора і контролера */
    static QEvt const startEvt = QEVT_INITIALIZER(START_SIG);
    QACTIVE_PUBLISH(&startEvt, (void *)0);
}

void QF_onCleanup(void) {}

void vApplicationTickHook(void)
{
    BaseType_t woken = pdFALSE;
    QTIMEEVT_TICK_FROM_ISR(0U, &woken, (void *)0);
    portYIELD_FROM_ISR(woken);
}

void vApplicationGetIdleTaskMemory(StaticTask_t **ppxIdleTaskTCBBuffer,
                                   StackType_t **ppxIdleTaskStackBuffer,
                                   uint32_t *pulIdleTaskStackSize)
{
    static StaticTask_t xIdleTaskTCB;
    static StackType_t uxIdleTaskStack[configMINIMAL_STACK_SIZE];
    *ppxIdleTaskTCBBuffer = &xIdleTaskTCB;
    *ppxIdleTaskStackBuffer = uxIdleTaskStack;
    *pulIdleTaskStackSize = configMINIMAL_STACK_SIZE;
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    uart_puts("\r\nFATAL: stack overflow in ");
    if (pcTaskName) uart_puts(pcTaskName);
    uart_puts("\r\n");
    __disable_irq();
    for (;;) {}
}

void vApplicationMallocFailedHook(void)
{
    uart_puts("\r\nFATAL: malloc failed\r\n");
    __disable_irq();
    for (;;) {}
}

/* ---------- Ініціалізація AO ---------- */
void BSP_init(void)
{
    static QF_MPOOL_EL(SampleEvt) samplePool[12];
    static QF_MPOOL_EL(BusReqEvt) busPool[20]; /* також LogEvt; запас під LONG+IMU */
    static QF_MPOOL_EL(LineEvt)   linePool[8];
    static QSubscrList subscrSto[MAX_PUB_SIG];

    Q_ASSERT(sizeof(LogEvt) <= sizeof(busPool[0]));
    Q_ASSERT(sizeof(samplePool[0]) <= sizeof(busPool[0]));
    Q_ASSERT(sizeof(busPool[0]) <= sizeof(linePool[0]));
    QF_poolInit(samplePool, sizeof(samplePool), sizeof(samplePool[0]));
    QF_poolInit(busPool,    sizeof(busPool),    sizeof(busPool[0]));
    QF_poolInit(linePool,   sizeof(linePool),   sizeof(linePool[0]));

    QActive_psInit(subscrSto, Q_DIM(subscrSto));

    tasks_init();
    {
        mpu6050_t imu;
        (void)MPU6050_Init(&imu);
    }

    Bus_ctor();
    Sensor_ctor();
    Controller_ctor();
    Console_ctor();
    Logger_ctor();
    Capture_ctor();
}
