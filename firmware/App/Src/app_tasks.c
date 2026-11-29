#include "app_tasks.h"
#include "mpu6050.h"
#include "w25q64.h"
#include "main.h"
#include "bsp.h"
#include "sensor.h"
#include <string.h>

perf_stat_t st_imu          = { .name = "imu" };
perf_stat_t st_btn_latency  = { .name = "btn_latency" };
perf_stat_t st_flash_log    = { .name = "flash_log" };
perf_stat_t st_uart_cmd     = { .name = "uart_cmd" };
perf_stat_t st_long_op      = { .name = "long_op" };
perf_stat_t st_lcd          = { .name = "lcd" };
perf_stat_t st_loop         = { .name = "loop" };

static volatile uint32_t btn_t_event;
static volatile uint8_t  btn_pending;

static int32_t  imu_jitter_min = 0x7FFFFFFF;
static int32_t  imu_jitter_max = -0x7FFFFFFF;
static uint32_t imu_missed;

void tasks_init(void)
{
    GPIO_InitTypeDef g = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE();
    g.Pin = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &g);
}

void tasks_on_button_isr(void)
{
    btn_t_event = perf_now();
    btn_pending = 1;
    PROBE_BTN_ON();
}

#define IMU_PERIOD_US   20000
#define IMU_MISS_US     30000

void sensor_on_period(uint32_t now_us, int32_t dt_us)
{
    (void)now_us;
    int32_t jitter = dt_us - IMU_PERIOD_US;
    if (jitter < imu_jitter_min) imu_jitter_min = jitter;
    if (jitter > imu_jitter_max) imu_jitter_max = jitter;
    if (dt_us > IMU_MISS_US) imu_missed++;
    perf_add(&st_imu, (uint32_t)((dt_us > 0) ? dt_us : 0));
}

void sensor_on_missed(void)
{
    imu_missed++;
}

void imu_task(void) { /* залишено для сумісності ЛР3/4; у ЛР5 — AO Sensor */ }
void button_task(void)
{
    if (!btn_pending) return;
    btn_pending = 0;
    perf_add(&st_btn_latency, perf_now() - btn_t_event);
    PROBE_BTN_OFF();
}
void flash_log_task(void) {}
void lcd_task(void) {}
void long_op_start(void) {}
uint8_t long_op_busy(void) { return 0; }

void print_stat_func(const perf_stat_t *s)
{
    if (!s->count) return;
    uart_puts("STAT name=");
    uart_puts(s->name);
    uart_puts(" n="); uart_put_u32((uint32_t)s->count);
    uart_puts(" min_us="); uart_put_u32(perf_cycles_to_us(s->min));
    uart_puts(" avg_us="); uart_put_u32(perf_avg_us(s));
    uart_puts(" max_us="); uart_put_u32(perf_cycles_to_us(s->max));
    uart_puts("\r\n");
}

void tasks_print_stats(void)
{
    print_stat_func(&st_imu);
    print_stat_func(&st_btn_latency);
    print_stat_func(&st_flash_log);
    print_stat_func(&st_uart_cmd);
    print_stat_func(&st_long_op);
    print_stat_func(&st_lcd);
    print_stat_func(&st_loop);

    /* після RESET без нових семплів не друкуємо sentinel ±2^31-1 */
    if (st_imu.count == 0U) {
        uart_puts("IMU jitter_min_us=0 jitter_max_us=0 missed=");
        uart_put_u32(imu_missed);
        uart_puts("\r\n");
    } else {
        uart_puts("IMU jitter_min_us="); uart_put_i32(imu_jitter_min);
        uart_puts(" jitter_max_us="); uart_put_i32(imu_jitter_max);
        uart_puts(" missed="); uart_put_u32(imu_missed);
        uart_puts("\r\n");
    }
}

void tasks_reset_stats(void)
{
    memset(&st_imu, 0, sizeof(st_imu));                 st_imu.name = "imu";
    memset(&st_btn_latency, 0, sizeof(st_btn_latency)); st_btn_latency.name = "btn_latency";
    memset(&st_flash_log, 0, sizeof(st_flash_log));     st_flash_log.name = "flash_log";
    memset(&st_uart_cmd, 0, sizeof(st_uart_cmd));       st_uart_cmd.name = "uart_cmd";
    memset(&st_long_op, 0, sizeof(st_long_op));         st_long_op.name = "long_op";
    memset(&st_lcd, 0, sizeof(st_lcd));                 st_lcd.name = "lcd";
    memset(&st_loop, 0, sizeof(st_loop));               st_loop.name = "loop";
    imu_missed = 0;
    imu_jitter_min = 0x7FFFFFFF;
    imu_jitter_max = -0x7FFFFFFF;
    Sensor_resetPhase(); /* щоб після RESET не було dt≈0/40мс */
}

int32_t  tasks_imu_jitter_min(void) { return imu_jitter_min; }
int32_t  tasks_imu_jitter_max(void) { return imu_jitter_max; }
uint32_t tasks_imu_missed(void)     { return imu_missed; }
