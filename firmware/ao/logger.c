#include "logger.h"
#include "signals.h"
#include "ao_bus.h"
#include "app_tasks.h"
#include "perf.h"
#include "bsp.h"

Q_DEFINE_THIS_FILE

static Logger l_logger;
QActive * const AO_Logger = &l_logger.super;

static QEvtPtr l_loggerQSto[16];
static StackType_t l_loggerStack[160];

static QState Logger_initial(Logger * const me, void const * const par);
static QState Logger_idle(Logger * const me, QEvt const * const e);
static QState Logger_busy(Logger * const me, QEvt const * const e);

void Logger_ctor(void)
{
    Logger * const me = &l_logger;
    QActive_ctor(&me->super, Q_STATE_CAST(&Logger_initial));
    QTimeEvt_ctorX(&me->poll, &me->super, POLL_SIG, 0U);
    QEQueue_init(&me->deferQueue, me->deferSto, Q_DIM(me->deferSto));
    me->addr = 0x0010U;
    me->waiting = 0U;
    QActive_setAttr(&me->super, TASK_NAME_ATTR, "Log");
    QActive_start(&me->super,
                  (QPrioSpec)2U,
                  l_loggerQSto, Q_DIM(l_loggerQSto),
                  l_loggerStack, sizeof(l_loggerStack),
                  (void *)0);
}

static QState Logger_initial(Logger * const me, void const * const par)
{
    (void)par;
    QActive_subscribe(&me->super, START_SIG);
    QActive_subscribe(&me->super, ALARM_SIG);
    return Q_TRAN(&Logger_idle);
}

static void Logger_requestWrite(Logger * const me, uint8_t byte)
{
    BusReqEvt *req = Q_NEW_X(BusReqEvt, 0U, BUS_REQ_SIG);
    if (req) {
        req->op = (uint8_t)BUS_OP_FLASH_WRITE;
        req->addr = me->addr;
        req->byte = byte;
        req->requester = &me->super;
        if (!QACTIVE_POST_X(AO_Bus, &req->super, 0U, me)) {
            QF_gc(&req->super);
        }
        me->addr++;
        if (me->addr > 0x00FFU) me->addr = 0x0010U;
    }
}

static QState Logger_idle(Logger * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case Q_ENTRY_SIG:
        (void)QActive_recall(&me->super, &me->deferQueue);
        /* періодичний журнал кожні 5 с */
        QTimeEvt_armX(&me->poll, 5000U, 5000U);
        status_ = Q_HANDLED();
        break;
    case Q_EXIT_SIG:
        QTimeEvt_disarm(&me->poll);
        status_ = Q_HANDLED();
        break;
    case POLL_SIG:
    case LOG_SIG: {
        uint32_t t0 = perf_now();
        uint8_t byte = (e->sig == LOG_SIG)
            ? (uint8_t)(Q_EVT_CAST(LogEvt)->code & 0xFF)
            : (uint8_t)(t0 & 0xFF);
        Logger_requestWrite(me, byte);
        perf_add(&st_flash_log, perf_now() - t0);
        status_ = Q_TRAN(&Logger_busy);
        break;
    }
    case ALARM_SIG:
        Logger_requestWrite(me, 0xA5U);
        status_ = Q_TRAN(&Logger_busy);
        break;
    case START_SIG:
        status_ = Q_HANDLED();
        break;
    default:
        status_ = Q_SUPER(&QHsm_top);
        break;
    }
    return status_;
}

static QState Logger_busy(Logger * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case LOG_SIG:
    case POLL_SIG:
        (void)QActive_defer(&me->super, &me->deferQueue, e);
        status_ = Q_HANDLED();
        break;
    case BUS_DONE_SIG: {
        BusReqEvt const *done = Q_EVT_CAST(BusReqEvt);
        if (done->requester == &me->super) {
            /* якщо був replyTo у LOG — можна відповісти LOG_DONE */
            status_ = Q_TRAN(&Logger_idle);
        } else {
            status_ = Q_HANDLED();
        }
        break;
    }
    default:
        status_ = Q_SUPER(&QHsm_top);
        break;
    }
    return status_;
}
