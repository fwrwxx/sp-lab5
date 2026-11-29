# Діаграми станів AO (відповідають коду)

## Готові PNG (для звіту)

| Файл | Зміст |
|---|---|
| [`controller.png`](controller.png) | AO Controller: idle + суперстан **active** (streaming / calibrating / operating) |
| [`sensor.png`](sensor.png) | AO Sensor: idle + суперстан **sampling** (ready / waitBus) + fault |
| [`seq-S3.png`](seq-S3.png) | Sequence S3: IMU sample + LONG/Capture |

Також є SVG-копії поруч.

## Controller (ієрархічна) — `controller.c`

```plantuml
@startuml Controller
[*] --> idle
idle --> streaming : START
idle --> calibrating : BUTTON
calibrating --> streaming : TIMEOUT / CALIB_DONE

state active {
  streaming --> operating : BUTTON / START_OP
  operating --> streaming : CAPTURE_DONE
  operating --> streaming : TIMEOUT / CANCEL→Capture
}
active --> idle : CMD_RESET
active : ALARM / uart "CTRL ALARM"
@enduml
```

## Sensor (ієрархічна) — `sensor.c`

```plantuml
@startuml Sensor
[*] --> idle
idle --> ready : START

state sampling {
  ready --> waitBus : TICK / BUS_REQ
  waitBus --> ready : BUS_DONE(ok) / POST SAMPLE_READY
  waitBus --> fault : 3 fails / ALARM (once)
}
fault --> ready : TICK(retry 2s)
sampling : ENTRY arm 20 ms tick
@enduml
```

TICK періодичний у суперстані **sampling** (20 мс). `SAMPLE_READY` іде `POST_X` → Controller.

## Bus — `bus.c`

```
[*] --> free
free : BUS_REQ → xfer → BUS_DONE(reply)
free --> fault : 3 fails
fault --> free : TIMEOUT(10 ms)
```

## Console / Logger / Capture

| AO | Стани | Ключові події |
|---|---|---|
| Console | `waiting` | `LINE` → `cmd_handle_line` |
| Logger | `idle` ↔ `busy` | `POLL`/`LOG`/`ALARM` → `BUS_REQ`; defer; `BUS_DONE` |
| Capture | `idle` → `working` | `CAPTURE_REQ` → `CHUNK`×N → Bus JEDEC → `CAPTURE_DONE` |
