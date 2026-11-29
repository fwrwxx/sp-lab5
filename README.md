# Лабораторна робота №5 — QP/C поверх FreeRTOS

Продукт (Motion-Mirroring Teleoperator) перенесено на модель активних об’єктів QP/C. Ядро — FreeRTOS з ЛР4; вбудовані ядра QP (QV/QK/QXK) не використовуються.

**Ліцензія QP/C:** GPLv3 (навчальне використання).

Форма виконання: **B (симулятор Wokwi)**.

**Повний обсяг здачі:** звіт [`docs/lab5-report.md`](docs/lab5-report.md) · порівняння [`docs/comparison.md`](docs/comparison.md) · дизайн QP [`docs/qp-design.md`](docs/qp-design.md).

ЛР4 (для порівняння S3): [fwrwxx/sp-lab4](https://github.com/fwrwxx/sp-lab4).

## Активні об’єкти

| AO | Prio | Призначення |
|---|---|---|
| Bus | 6 | Власник шини I²C/SPI |
| Sensor | 5 | IMU 5 мс через Bus, publish `SAMPLE_READY` |
| Controller | 4 | Ієрархічна МС, кнопка, серво |
| Console | 3 | UART-команди (`LINE_SIG`) |
| Logger | 2 | Журнал flash через Bus |
| Capture | 1 | Довга операція C кроками RTC |

Деталі: [`docs/qp-design.md`](docs/qp-design.md).

## Середовище (Docker + Colima)

```bash
# один раз
brew install colima docker
colima start
docker build -t stm32-build -f docker/Dockerfile .

# збірка
export DOCKER_HOST="unix://${HOME}/.colima/default/docker.sock"
make build
```

Артефакти: `firmware/build/firmware.hex`, `firmware/build/firmware.elf`.

## Wokwi

1. Відкрийте каталог `docker/` у [Wokwi](https://wokwi.com) або розширенні VS Code / Cursor.
2. `wokwi.toml` вказує на `firmware/build/firmware.hex` і `.elf` (після `make build`).
3. Serial Monitor: 115200 8N1. Команди: `STATS`, `RESET`, `LONG`, `TASKS`, `STACK`, `HEAP`.
4. Кнопка USER / PC13 → `BUTTON_SIG`. Орієнтацію MPU-6050 змінюйте слайдерами.

CLI (опційно, потрібен токен з https://wokwi.com/dashboard/ci):

```bash
export WOKWI_CLI_TOKEN=...
./tools/bin/wokwi-cli . --timeout 30000 --expect-text "Lab 5" --serial-log-file /tmp/lab5.log
```

## Перевірка принципів QP (п. 4.4)

```bash
grep -rnE 'xSemaphore|xQueue|vTaskDelay|TaskNotify|EventGroup|xTimer' \
  firmware/ao firmware/App --include='*.c' | grep -v bsp.c
grep -rn 'HAL_Delay' firmware/ao firmware/App
```

У файлах AO не має бути API синхронізації FreeRTOS. Вимірювальні команди в `cmd.c` (`TASKS`/`STACK`/`HEAP`) — виняток BSP/метрик.
