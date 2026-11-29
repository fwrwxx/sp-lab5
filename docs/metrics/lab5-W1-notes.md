# W1 — відмова IMU (форма B / Wokwi)

**Що змінено на тесті:** у `diagram.json` прибрано `PB9↔imu1:SDA` та `PB8↔imu1:SCL`.  
**Бекап:** `diagram.normal.json` (після тесту схему повернуто).

## Результат прогону (2026-11-27)

Система **не зависла**. Після BOOT пішов потік:

```text
=== Lab 5: QP/C on FreeRTOS ===
BOOT QP/C+FreeRTOS
CTRL ALARM
CTRL ALARM
... (багато разів — retry Sensor fault кожні ~100 мс)
```

| Спостереження | Результат |
|---|---|
| Система не зависла | Так (BOOT + Serial живий) |
| Є `CTRL ALARM` | Так |
| IMU недоступний → AO Sensor → fault → ALARM | Підтверджено |
| Скрін | `docs/captures/09-W1-imu-off.png` (збережи з Wokwi) |

**Висновок для звіту:** при від’єднанні I²C IMU QP/C+FreeRTOS реагує подією `ALARM` (Controller друкує `CTRL ALARM`), застосунок продовжує працювати без `Q_onError`/hang.

*Після тесту:* firmware оновлено — ALARM шлеться **один раз**, retry fault раз на 2 с (без спаму в Serial).
