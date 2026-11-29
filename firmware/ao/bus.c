#include "ao_bus.h"
#include "signals.h"
#include "mpu6050.h"
#include "w25q64.h"
#include "bsp.h"

Q_DEFINE_THIS_FILE

static Bus l_bus;
QActive * const AO_Bus = &l_bus.super;

static QEvtPtr l_busQSto[16];
static StackType_t l_busStack[160];

static QState Bus_initial(Bus * const me, void const * const par);
static QState Bus_free(Bus * const me, QEvt const * const e);
static QState Bus_fault(Bus * const me, QEvt const * const e);

static void Bus_reply(BusReqEvt const * const req, uint8_t status,
                      int16_t ax, int16_t ay, int16_t az, uint8_t byte)
{
    BusReqEvt *done = Q_NEW_X(BusReqEvt, 0U, BUS_DONE_SIG);
    if (done != (BusReqEvt *)0) {
        done->op = req->op;
        done->status = status;
        done->addr = req->addr;
        done->byte = byte;
        done->ax = ax;
        done->ay = ay;
        done->az = az;
        done->requester = req->requester;
        if (!QACTIVE_POST_X(req->requester, &done->super, 0U, AO_Bus)) {
            QF_gc(&done->super);
        }
    }
}

static uint8_t Bus_doXfer(BusReqEvt const * const req,
                          int16_t *ax, int16_t *ay, int16_t *az, uint8_t *byte)
{
    *ax = 0; *ay = 0; *az = 0; *byte = 0;
    switch (req->op) {
    case BUS_OP_IMU_READ: {
        mpu6050_t imu;
        PROBE_IMU_ON();
        if (MPU6050_ReadAccelXYZ(&imu, ax, ay, az) != 0) {
            PROBE_IMU_OFF();
            return 1U;
        }
        PROBE_IMU_OFF();
        return 0U;
    }
    case BUS_OP_FLASH_JEDEC: {
        uint8_t id[3];
        if (W25Q64_ReadJedec(id) != 0) return 1U;
        *byte = id[0];
        return 0U;
    }
    case BUS_OP_FLASH_WRITE:
        return (W25Q64_WriteByte(req->addr, req->byte) != 0) ? 1U : 0U;
    default:
        return 1U;
    }
}

void Bus_ctor(void)
{
    Bus * const me = &l_bus;
    QActive_ctor(&me->super, Q_STATE_CAST(&Bus_initial));
    QTimeEvt_ctorX(&me->recover, &me->super, TIMEOUT_SIG, 0U);
    QEQueue_init(&me->deferQueue, me->deferSto, Q_DIM(me->deferSto));
    QActive_setAttr(&me->super, TASK_NAME_ATTR, "Bus");
    QActive_start(&me->super,
                  (QPrioSpec)6U,
                  l_busQSto, Q_DIM(l_busQSto),
                  l_busStack, sizeof(l_busStack),
                  (void *)0);
}

static QState Bus_initial(Bus * const me, void const * const par)
{
    (void)par;
    me->fails = 0U;
    return Q_TRAN(&Bus_free);
}

static QState Bus_free(Bus * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case BUS_REQ_SIG: {
        BusReqEvt const *req = Q_EVT_CAST(BusReqEvt);
        int16_t ax, ay, az;
        uint8_t byte;
        uint8_t st = Bus_doXfer(req, &ax, &ay, &az, &byte);
        Bus_reply(req, st, ax, ay, az, byte);
        if (st != 0U) {
            if (++me->fails >= 3U) {
                status_ = Q_TRAN(&Bus_fault);
                break;
            }
        } else {
            me->fails = 0U;
        }
        status_ = Q_HANDLED();
        break;
    }
    default:
        status_ = Q_SUPER(&QHsm_top);
        break;
    }
    return status_;
}

static QState Bus_fault(Bus * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case Q_ENTRY_SIG:
        QTimeEvt_armX(&me->recover, 10U, 0U);
        status_ = Q_HANDLED();
        break;
    case Q_EXIT_SIG:
        QTimeEvt_disarm(&me->recover);
        status_ = Q_HANDLED();
        break;
    case BUS_REQ_SIG: {
        BusReqEvt const *req = Q_EVT_CAST(BusReqEvt);
        Bus_reply(req, 1U, 0, 0, 0, 0);
        status_ = Q_HANDLED();
        break;
    }
    case TIMEOUT_SIG:
        me->fails = 0U;
        status_ = Q_TRAN(&Bus_free);
        break;
    default:
        status_ = Q_SUPER(&QHsm_top);
        break;
    }
    return status_;
}
