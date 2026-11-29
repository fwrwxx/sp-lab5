#include "cmd.h"
#include "app_tasks.h"
#include "perf.h"
#include "bsp.h"
#include "signals.h"
#include "controller.h"
#include "capture.h"
#include "sensor.h"
#include "FreeRTOS.h"
#include "task.h"
#include <string.h>
#include <ctype.h>

void cmd_rx_byte(uint8_t b)
{
    (void)b; /* у ЛР5 байти збирає USART ISR → LINE_SIG */
}

static void cmd_trim(char *line)
{
    char *s = line;
    while (*s && isspace((unsigned char)*s)) s++;
    if (s != line) {
        memmove(line, s, strlen(s) + 1U);
    }
    size_t n = strlen(line);
    while (n > 0U && isspace((unsigned char)line[n - 1U])) {
        line[--n] = '\0';
    }
}

static int cmd_eq(char const *a, char const *b)
{
    while (*a && *b) {
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

void cmd_handle_line(char *line)
{
    cmd_trim(line);
    if (line[0] == '\0') {
        return; /* порожній Enter — без ERR */
    }

    if (cmd_eq(line, "STATS") || cmd_eq(line, "STAT")) {
        tasks_print_stats();
    } else if (cmd_eq(line, "RESET")) {
        /* лише лічильники; AO Sensor/Controller не зупиняємо */
        tasks_reset_stats();
        uart_puts("OK RESET\r\n");
    } else if (cmd_eq(line, "LOAD 2")) {
        uart_puts("OK LOAD S2\r\n");
    } else if (cmd_eq(line, "LOAD 3")) {
        uart_puts("OK LOAD S3\r\n");
    } else if (cmd_eq(line, "LONG") || cmd_eq(line, "START")) {
        static QEvt const op = QEVT_INITIALIZER(START_OP_SIG);
        if (QACTIVE_POST_X(AO_Controller, &op, 0U, (void *)0)) {
            uart_puts("OK LONG\r\n");
        } else {
            uart_puts("BUSY LONG\r\n");
        }
    } else if (cmd_eq(line, "STACK") || cmd_eq(line, "STACKRTOS")) {
        TaskStatus_t st[10];
        UBaseType_t n = uxTaskGetSystemState(st, 10, NULL);
        for (UBaseType_t i = 0; i < n; i++) {
            uart_puts("STACK ");
            uart_puts(st[i].pcTaskName);
            uart_puts(" free_words=");
            uart_put_u32(st[i].usStackHighWaterMark);
            uart_puts("\r\n");
        }
    } else if (cmd_eq(line, "HEAP") || cmd_eq(line, "HEAPRTOS")) {
        uart_puts("HEAP total=");
        uart_put_u32((uint32_t)configTOTAL_HEAP_SIZE);
        uart_puts(" free=");
        uart_put_u32((uint32_t)xPortGetFreeHeapSize());
        uart_puts("\r\n");
    } else if (cmd_eq(line, "TASKS")) {
        TaskStatus_t st[10];
        UBaseType_t n = uxTaskGetSystemState(st, 10, NULL);
        uart_puts("=== AO / TASK STATE ===\r\n");
        for (UBaseType_t i = 0; i < n; i++) {
            uart_puts(st[i].pcTaskName);
            uart_puts(" prio="); uart_put_u32(st[i].uxCurrentPriority);
            uart_puts(" state="); uart_put_u32((uint32_t)st[i].eCurrentState);
            uart_puts(" stack="); uart_put_u32(st[i].usStackHighWaterMark);
            uart_puts("\r\n");
        }
    } else if (cmd_eq(line, "HELP") || cmd_eq(line, "?")) {
        uart_puts("CMD: STATS RESET LONG LOAD 2|3 TASKS STACK HEAP\r\n");
    } else if (cmd_eq(line, "TICK100") || cmd_eq(line, "TICK1000")) {
        uart_puts("TICK rate change requires rebuild\r\n");
    } else {
        uart_puts("ERR unknown (HELP)\r\n");
    }
}
