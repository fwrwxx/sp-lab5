# Лабораторна робота №5 — QP/C поверх FreeRTOS

Продукт (Motion-Mirroring Teleoperator) перенесено на модель активних об’єктів QP/C. Ядро — FreeRTOS з ЛР4; вбудовані ядра QP (QV/QK/QXK) не використовуються.

Форма виконання: **B (симулятор Wokwi)**.

## Активні об’єкти

| AO | Prio | Призначення |
|---|---|---|
| Bus | 6 | Власник шини I²C/SPI |
| Sensor | 5 | IMU 5 мс через Bus, publish `SAMPLE_READY` |
| Controller | 4 | Ієрархічна МС, кнопка, серво |
| Console | 3 | UART-команди (`LINE_SIG`) |
| Logger | 2 | Журнал flash через Bus |
| Capture | 1 | Довга операція C кроками RTC |
