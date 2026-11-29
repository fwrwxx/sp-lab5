# ЛР5: QP/C поверх FreeRTOS — проєктування AO

Форма виконання: **B (Wokwi)**. Ядро: FreeRTOS (ЛР4). Вбудовані ядра QP (QV/QK/QXK) **не** використовуються.  
Ліцензія QP/C: **GPLv3**.

## 1. Активні об’єкти та пріоритети

| AO | Prio | Стек | Черга | Роль | Обґрунтування PRD |
|---|---|---|---|---|---|
| Bus | 6 | 192 сл. | 16 | Власник I²C/SPI | Короткий обмін, вище клієнтів (п. 5.8) |
| Sensor | 5 | 192 / черга 32 | 32 | IMU через Bus, період ≈20 мс | FR-01/02 |
| Controller | 4 | 256 | 20 | Ієрархічна МС, кнопка, серво, START_OP | FR-03/04/09 |
| Console | 3 | 256 | 16 | UART TX + розбір команд | FR-09/10 |
| Logger | 2 | 192 | 16 | Журнал flash через Bus | FR-07 |
| Capture | 1 | 192 | 8 | LONG кроками RTC (`CHUNK`) | не блокує Controller |

Інших прикладних задач немає (лише Idle + задачі AO).

## 2. Заміна механізмів ЛР4 → ЛР5

| ЛР4 | ЛР5 |
|---|---|
| `vEventTask` | AO **Controller** (idle / active{streaming, calibrating, operating}) |
| `vSensorTask` + `vTaskDelayUntil(10)` | AO **Sensor** + `QTimeEvt` (пауза 10 мс; період семплу ≈20 мс) |
| `vCmdTask` + stream buffer | AO **Console** + `LINE_SIG` з USART ISR |
| `vLoggerTask` + `qLog` | AO **Logger** + `LOG` / `POLL` + defer |
| `vLongOpTask` + notify | AO **Capture** + `CAPTURE_REQ` / `CHUNK` |
| `busMutex` | AO **Bus** (`BUS_REQ` / `BUS_DONE`) |
| `xSemaphore` / `xQueue` / `vTaskDelay` у App AO | **немає** (п. 4.4) |

## 3. Події

| Сигнал | Тип | Шлях |
|---|---|---|
| `BUTTON_SIG` | статична | EXTI → Controller |
| `LINE_SIG` | динамічна | USART ISR → Console (`POST_X`) |
| `TICK_SIG` | QTimeEvt | Sensor (лише стан `ready`) |
| `BUS_REQ` / `BUS_DONE` | динамічна | Sensor/Logger/Capture ↔ Bus |
| `SAMPLE_READY_SIG` | publish | Sensor → Controller |
| `START_SIG` | publish | `QF_onStartup` |
| `CAPTURE_REQ` / `CAPTURE_DONE` / `CHUNK` | прямі | Controller ↔ Capture |
| `LOG_SIG` / `POLL_SIG` | динамічна / таймер | Capture → Logger; Logger |
| `ALARM_SIG` | publish | Sensor fault |
| `CMD_RESET_SIG` | publish | (зарезервовано; команда `RESET` лише чистить STATS) |

## 4. AO-власники ресурсів

| Ресурс | Власник | Клієнти | Протокол | Збій |
|---|---|---|---|---|
| I²C + SPI (шина) | **Bus** | Sensor, Logger, Capture | `BUS_REQ` → xfer → `BUS_DONE` | стан `fault`, TIMEOUT 10 мс |
| UART TX | **Console** (+ `uart_puts` у BSP) | усі через Console/команди | `LINE_SIG` | POST_X: втрата рядка без assert |

## 5. Перевірка п. 4.4

```bash
grep -rnE 'xSemaphore|xQueue|vTaskDelay|TaskNotify|EventGroup|xTimer' \
  firmware/ao firmware/App --include='*.c' | grep -vE 'bsp\.c|cmd\.c' || true
grep -rn 'HAL_Delay' firmware/ao firmware/App || true
```

**Результат:** порожньо для AO.  
**Виняток:** `cmd.c` — `uxTaskGetSystemState` / heap для `TASKS`/`STACK`/`HEAP` (метрики, дозволено в BSP/вимірюваннях).

## 6. Діаграми

Див. `docs/statecharts/` (стани і сигнали = імена в `firmware/ao/*.c`).
