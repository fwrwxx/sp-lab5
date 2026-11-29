#include "capture.h"
#include "signals.h"
#include "controller.h"
#include "logger.h"
#include "ao_bus.h"
#include "app_tasks.h"
#include "perf.h"
#include "bsp.h"

Q_DEFINE_THIS_FILE

static Capture l_capture;
QActive * const AO_Capture = &l_capture.super;

static QEvtPtr l_capQSto[12];
static StackType_t l_capStack[160];
static QEvt const l_chunkEvt = QEVT_INITIALIZER(CHUNK_SIG);
static QEvt const l_doneEvt = QEVT_INITIALIZER(CAPTURE_DONE_SIG);

static QState Capture_initial(Capture * const me, void const * const par);
static QState Capture_idle(Capture * const me, QEvt const * const e);
static QState Capture_working(Capture * const me, QEvt const * const e);

static void Capture_finish(Capture * const me)
{
    uint32_t dt = perf_now() - me->t0;
    perf_add(&st_long_op, dt);
    PROBE_LONG_OFF();
    (void)QACTIVE_POST_X(AO_Controller, &l_doneEvt, 0U, me);
}

void Capture_ctor(void)
{
    Capture * const me = &l_capture;
    QActive_ctor(&me->super, Q_STATE_CAST(&Capture_initial));
    QActive_setAttr(&me->super, TASK_NAME_ATTR, "Cap");
    QActive_start(&me->super,
                  (QPrioSpec)1U,
                  l_capQSto, Q_DIM(l_capQSto),
                  l_capStack, sizeof(l_capStack),
                  (void *)0);
}

static QState Capture_initial(Capture * const me, void const * const par)
{
    (void)par;
    me->chunksLeft = 0U;
    me->t0 = 0U;
    return Q_TRAN(&Capture_idle);
}

static QState Capture_idle(Capture * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case CAPTURE_REQ_SIG:
        me->chunksLeft = 8U;
        me->t0 = perf_now();
        PROBE_LONG_ON();
        (void)QACTIVE_POST_X(&me->super, &l_chunkEvt, 0U, me);
        status_ = Q_TRAN(&Capture_working);
        break;
    case CANCEL_SIG:
    case CAPTURE_DONE_SIG:
    case BUS_DONE_SIG:
        status_ = Q_HANDLED();
        break;
    default:
        status_ = Q_SUPER(&QHsm_top);
        break;
    }
    return status_;
}

static QState Capture_working(Capture * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case CHUNK_SIG: {
        for (volatile uint32_t i = 0; i < 800U; i++) {
            __NOP();
        }
        if (me->chunksLeft > 0U) {
            me->chunksLeft--;
        }
        if (me->chunksLeft == 0U) {
            BusReqEvt *req = Q_NEW_X(BusReqEvt, 0U, BUS_REQ_SIG);
            if (req) {
                req->op = (uint8_t)BUS_OP_FLASH_JEDEC;
                req->requester = &me->super;
                if (!QACTIVE_POST_X(AO_Bus, &req->super, 0U, me)) {
                    QF_gc(&req->super);
                    Capture_finish(me);
                    status_ = Q_TRAN(&Capture_idle);
                    break;
                }
            } else {
                Capture_finish(me);
                status_ = Q_TRAN(&Capture_idle);
                break;
            }
            {
                LogEvt *le = Q_NEW_X(LogEvt, 0U, LOG_SIG);
                if (le) {
                    le->t_us = perf_now();
                    le->code = 0xC0U;
                    le->replyTo = &me->super;
                    if (!QACTIVE_POST_X(AO_Logger, &le->super, 0U, me)) {
                        QF_gc(&le->super);
                    }
                }
            }
            status_ = Q_HANDLED(); /* чекаємо BUS_DONE */
        } else {
            (void)QACTIVE_POST_X(&me->super, &l_chunkEvt, 0U, me);
            status_ = Q_HANDLED();
        }
        break;
    }
    case BUS_DONE_SIG:
        Capture_finish(me);
        status_ = Q_TRAN(&Capture_idle);
        break;
    case CANCEL_SIG:
        me->chunksLeft = 0U;
        PROBE_LONG_OFF();
        status_ = Q_TRAN(&Capture_idle);
        break;
    case CAPTURE_REQ_SIG:
    case START_OP_SIG:
        status_ = Q_HANDLED(); /* вже працюємо — не копимо чергу */
        break;
    default:
        status_ = Q_SUPER(&QHsm_top);
        break;
    }
    return status_;
}
