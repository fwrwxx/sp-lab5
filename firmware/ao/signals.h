#ifndef SIGNALS_H
#define SIGNALS_H

#include "qpc.h"
#include <stdint.h>

/* ===== Сигнали (починаються з Q_USER_SIG) =====
 * Публіковані сигнали мають бути < MAX_PUB_SIG.
 */
enum AppSignals {
    /* спільні / Controller */
    CMD_RESET_SIG = Q_USER_SIG,
    START_SIG,
    START_OP_SIG,
    CALIB_DONE_SIG,
    TIMEOUT_SIG,
    BUTTON_SIG,
    SAMPLE_READY_SIG,
    ALARM_SIG,
    CAPTURE_DONE_SIG,

    /* Bus */
    BUS_REQ_SIG,
    BUS_DONE_SIG,

    /* Sensor */
    TICK_SIG,

    /* Console */
    LINE_SIG,

    /* Logger */
    LOG_SIG,
    LOG_DONE_SIG,
    POLL_SIG,

    /* Capture */
    CAPTURE_REQ_SIG,
    CANCEL_SIG,
    CHUNK_SIG,

    MAX_PUB_SIG, /* межа publish-subscribe */
    MAX_SIG
};

/* Операції AO Bus */
enum BusOp {
    BUS_OP_IMU_READ = 0,
    BUS_OP_FLASH_JEDEC,
    BUS_OP_FLASH_WRITE
};

/* Запит / відповідь до Bus (динамічна подія) */
typedef struct {
    QEvt      super;
    uint8_t   op;
    uint8_t   status;     /* 0 = OK */
    uint16_t  addr;
    uint8_t   byte;
    int16_t   ax, ay, az;
    QActive  *requester;
} BusReqEvt;

/* Зразок IMU */
typedef struct {
    QEvt    super;
    int16_t ax, ay, az;
} SampleEvt;

/* Рядок UART-команди */
#define LINE_MAX_LEN 64
typedef struct {
    QEvt super;
    char line[LINE_MAX_LEN];
} LineEvt;

/* Запис у журнал */
typedef struct {
    QEvt     super;
    uint32_t t_us;
    uint16_t code;
    QActive *replyTo;
} LogEvt;

#endif /* SIGNALS_H */
