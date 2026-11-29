# Звіт з лабораторної роботи №5

**Студент(ка):** Shtyfliuk Olha (Штифлюк Ольга)  
**Група:** ІО-31

**Курс:** Системне програмування вбудованих систем  
**Тема:** QP/C поверх FreeRTOS — активні об’єкти, ресурси через події, порівняння трьох підходів  
**Форма:** B (Wokwi), стенд Nucleo-C031C6  

---

## 1. Мета

Перебудувати прошивку ЛР4 за моделлю активних об’єктів QP/C на тому ж FreeRTOS, повторити вимірювання S1–S3 і зробити фінальне порівняння super loop / FreeRTOS / QP+FreeRTOS з числами.

## 2. Схема активних об’єктів

Див. **`docs/qp-design.md`**: таблиця AO з пріоритетами, діаграма взаємодії (події), AO-власники Bus і Console.

| AO | prio | Роль |
|---|---|---|
| Bus | 6 | власник I²C/SPI |
| Sensor | 5 | семпл IMU ~20 мс |
| Controller | 4 | серво, LONG, кнопка |
| Console | 3 | UART-команди |
| Logger | 2 | flash log |
| Capture | 1 | довга операція LONG |

**Діаграми станів / sequence:**  
`docs/statecharts/controller.png`, `sensor.png`, `seq-S3.png`.  
**Logic Analyzer:** `docs/captures/08-logic-S3.png` (+ `lab5-S3.vcd`).

## 3. Таблиця заміни механізмів ЛР4

Повна таблиця в `qp-design.md` §2. Коротко: 5 задач + mutex → 6 AO; м’ютекс шини → Bus; stream buffer → `LINE_SIG`; `vTaskDelayUntil` → `QTimeEvt`.

## 4. Перевірка принципів (п. 4.4)

У `firmware/ao/` немає `xSemaphore*`, `vTaskDelay*`, `HAL_Delay`.  
Виняток: вимірювальні виклики FreeRTOS у `App/Src/cmd.c` (`TASKS` / `STACK` / `HEAP`).

## 5. Метрики ЛР5 (форма B / Wokwi)

| Сценарій | Файл | Ключові числа | Скрін |
|---|---|---|---|
| S1 | `metrics/lab5-S1.txt` | imu avg **19999** мкс, jitter **−2…+1**, missed **0** | `captures/02-S1-stats.png` |
| S2 | `metrics/lab5-S2.txt` | після RESET imu avg **19999**, jitter **−17…+1**, missed **0** | `captures/03-S2-stats.png` |
| S3 | `metrics/lab5-S3.txt` | imu avg **20026**, jitter **−1252…+2000**, missed **0**; long_op avg **≈37 мс**; btn_latency n=16 | `captures/04-S3-stats.png` |
| Пам’ять | `metrics/lab5-memory.txt` | Flash **≈31.2 КБ**, RAM **≈10.7 КБ (~88%)**; Cons free_words=12 | `captures/05-S3-tasks.png` |

Метод: `STATS` (TIM3), `TASKS`/`STACK` (FreeRTOS), `arm-none-eabi-size`.  
BOOT: `captures/01-boot.png`. Кнопка USER: `captures/06-S3-button.png`. MPU+серво: `captures/07-mpu-servo.png`.

## 6. Сценарії QP (п. 9.2–9.3)

| Сценарій | Статус | Результат | Артефакт |
|---|---|---|---|
| Інверсія / очікування шини (S3+LONG) | **зроблено** | `missed=0`, IMU не «залипає» на м’ютексі | `04-S3-stats.png`, `lab5-S3.txt` |
| Overflow черги з ISR | **зроблено** | був `Q_onError 630` → `POST_X` / `Q_NEW_X`, короткий Bus | журнал §9 |
| М’ютекс vs AO Bus | якісно | ЛР4 mutex vs ЛР5 Bus — `comparison.md` | — |
| W1 відмова IMU | **зроблено** | від’єднано SDA/SCL; Serial: `CTRL ALARM`; система не зависла | `09-W1-imu-off.png`, `metrics/lab5-W1-notes.md` |
| W2 потік UART | **зроблено** | ~70 команд `STATS`/`TASKS`, без `Q_onError`, imu avg≈20 мс | `10-W2-uart-flood.png`, `metrics/lab5-W2.txt` |
| LA / sequence S3 | **зроблено** | PulseView: `PROBE_IMU`, `PWM`, `UART_TX`; sequence PNG | `08-logic-S3.png`, `lab5-S3.vcd`, `statecharts/seq-S3.png` |

## 7. Фінальна порівняльна таблиця

Див. **`docs/comparison.md`** (оновлено під фінальні логи ЛР5).

## 8. Статус FR (три підходи)

| FR | ЛР3 | ЛР4 | ЛР5 |
|---|---|---|---|
| FR-01 IMU опитування | так (цикл) | так (task) | так (Sensor+Bus), період ≈20 мс |
| FR-02 орієнтація / джитер | частково | частково (mutex) | S1 ±1–2 мкс; S3 фазовий зсув, missed=0 |
| FR-03 PWM серво | так | так | Controller на `SAMPLE_READY` |
| FR-04 latency кнопки | погано в S3 | добре | `BUTTON`→Controller; btn_latency у S3 |
| FR-07 flash log | так | так | Logger→Bus |
| FR-09/10 UART | так | так | Console + STATS/RESET/LONG |

## 9. Журнал проблем (≥5, ≥2 про QP)

| # | Симптом | Root cause | Виправлення |
|---|---|---|---|
| 1 | `Q_onError qf_port id=630` | черга AO з Tick ISR / повний post | `POST_X` / `POST_X_FROM_ISR`; без довгих блокувань у Bus |
| 2 | `Q_onError qf_dyn id=630` під LONG | `Q_NEW` з `QF_NO_MARGIN` при вичерпаному pool | `Q_NEW_X(..., 0, ...)` |
| 3 | `jitter_min` як велике unsigned | друк `int32` через `uart_put_u32` | `uart_put_i32` |
| 4 | після RESET зникав `imu` / sentinel jitter | disarm/arm TICK між ready↔waitBus; sentinel у STATS | TICK у суперстані sampling 20 мс; jitter=0 якщо n=0 |
| 5 | спам `CTRL ALARM` у W1 | fault retry 100 мс + ALARM щоразу | ALARM один раз; retry 2 с |
| 6 | `long_op` довше за ЛР3/4 | Capture prio 1 витісняється Sensor/Bus | очікувано для порівняння |

## 10. Висновок

Для продукту з IMU і спільною шиною обрано **QP/C на FreeRTOS**: AO Bus усуває інверсію м’ютекса ЛР4 (`missed=0` у S3), ієрархічний Controller відокремлює LONG у Capture. Ціна — більша RAM і складність моделі подій. При жорсткішому ліміті RAM — FreeRTOS без QP або зменшення стеків AO.
