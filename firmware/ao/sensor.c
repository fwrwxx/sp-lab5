#include "sensor.h"
#include "signals.h"
#include "ao_bus.h"
#include "controller.h"
#include "logger.h"
#include "app_tasks.h"
#include "perf.h"
#include "bsp.h"

Q_DEFINE_THIS_FILE

static Sensor l_sensor;
QActive * const AO_Sensor = &l_sensor.super;

static QEvtPtr l_sensorQSto[24];
static StackType_t l_sensorStack[160];

static QState Sensor_initial(Sensor * const me, void const * const par);
static QState Sensor_idle(Sensor * const me, QEvt const * const e);
static QState Sensor_sampling(Sensor * const me, QEvt const * const e);
static QState Sensor_ready(Sensor * const me, QEvt const * const e);
static QState Sensor_waitBus(Sensor * const me, QEvt const * const e);
static QState Sensor_fault(Sensor * const me, QEvt const * const e);

static void Sensor_notePeriod(Sensor * const me)
{
    uint32_t now = perf_now();
    if (me->t_prev) {
        int32_t dt = (int32_t)perf_cycles_to_us(now - me->t_prev);
        sensor_on_period(now, dt);
    }
    me->t_prev = now;
}

void Sensor_ctor(void)
{
    Sensor * const me = &l_sensor;
    QActive_ctor(&me->super, Q_STATE_CAST(&Sensor_initial));
    QTimeEvt_ctorX(&me->tick, &me->super, TICK_SIG, 0U);
    QActive_setAttr(&me->super, TASK_NAME_ATTR, "Sensor");
    QActive_start(&me->super,
                  (QPrioSpec)5U,
                  l_sensorQSto, Q_DIM(l_sensorQSto),
                  l_sensorStack, sizeof(l_sensorStack),
                  (void *)0);
}

void Sensor_resetPhase(void)
{
    l_sensor.t_prev = 0U;
}

static QState Sensor_initial(Sensor * const me, void const * const par)
{
    (void)par;
    me->fails = 0U;
    me->waitTicks = 0U;
    me->alarmRaised = 0U;
    me->t_prev = 0U;
    QActive_subscribe(&me->super, START_SIG);
    return Q_TRAN(&Sensor_idle);
}

static QState Sensor_idle(Sensor * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case START_SIG:
        status_ = Q_TRAN(&Sensor_ready);
        break;
    default:
        status_ = Q_SUPER(&QHsm_top);
        break;
    }
    return status_;
}

/*
 * Один періодичний TICK 20 мс на ready+waitBus (без disarm між ними).
 * Період семплу міряється лише в ready при старті Bus-запиту → avg≈20 мс.
 */
static QState Sensor_sampling(Sensor * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case Q_ENTRY_SIG:
        QTimeEvt_armX(&me->tick, 20U, 20U);
        status_ = Q_HANDLED();
        break;
    case Q_EXIT_SIG:
        QTimeEvt_disarm(&me->tick);
        status_ = Q_HANDLED();
        break;
    case CMD_RESET_SIG:
        me->t_prev = 0U;
        status_ = Q_HANDLED();
        break;
    case BUS_DONE_SIG:
        status_ = Q_HANDLED(); /* запізнілий DONE */
        break;
    default:
        status_ = Q_SUPER(&QHsm_top);
        break;
    }
    return status_;
}

static QState Sensor_ready(Sensor * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case TICK_SIG: {
        Sensor_notePeriod(me);
        BusReqEvt *req = Q_NEW_X(BusReqEvt, 0U, BUS_REQ_SIG);
        if (req) {
            req->op = (uint8_t)BUS_OP_IMU_READ;
            req->requester = &me->super;
            req->addr = 0;
            req->byte = 0;
            if (QACTIVE_POST_X(AO_Bus, &req->super, 0U, me)) {
                me->waitTicks = 0U;
                status_ = Q_TRAN(&Sensor_waitBus);
            } else {
                QF_gc(&req->super);
                status_ = Q_HANDLED();
            }
        } else {
            status_ = Q_HANDLED();
        }
        break;
    }
    default:
        status_ = Q_SUPER(&Sensor_sampling);
        break;
    }
    return status_;
}

static QState Sensor_waitBus(Sensor * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case BUS_DONE_SIG: {
        BusReqEvt const *done = Q_EVT_CAST(BusReqEvt);
        if (done->requester != &me->super) {
            status_ = Q_HANDLED();
            break;
        }
        me->waitTicks = 0U;
        if (done->status == 0U) {
            me->fails = 0U;
            me->alarmRaised = 0U; /* відновились */
            SampleEvt *se = Q_NEW_X(SampleEvt, 0U, SAMPLE_READY_SIG);
            if (se) {
                se->ax = done->ax;
                se->ay = done->ay;
                se->az = done->az;
                if (!QACTIVE_POST_X(AO_Controller, &se->super, 0U, me)) {
                    QF_gc(&se->super);
                }
            }
            status_ = Q_TRAN(&Sensor_ready);
        } else if (++me->fails >= 3U) {
            if (!me->alarmRaised) {
                static QEvt const alarm = QEVT_INITIALIZER(ALARM_SIG);
                if (QACTIVE_POST_X(AO_Controller, &alarm, 0U, me)) {
                    me->alarmRaised = 1U;
                }
                (void)QACTIVE_POST_X(AO_Logger, &alarm, 0U, me);
            }
            status_ = Q_TRAN(&Sensor_fault);
        } else {
            status_ = Q_TRAN(&Sensor_ready);
        }
        break;
    }
    case TICK_SIG:
        /* не notePeriod і не новий REQ — один outstanding;
         * після 2 періодів (~40 мс) без DONE — кидаємо очікування */
        if (++me->waitTicks >= 2U) {
            me->waitTicks = 0U;
            status_ = Q_TRAN(&Sensor_ready);
        } else {
            status_ = Q_HANDLED();
        }
        break;
    default:
        status_ = Q_SUPER(&Sensor_sampling);
        break;
    }
    return status_;
}

static QState Sensor_fault(Sensor * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case Q_ENTRY_SIG:
        /* рідкий retry: не спамимо ALARM кожні 100 мс */
        QTimeEvt_armX(&me->tick, 2000U, 0U);
        status_ = Q_HANDLED();
        break;
    case Q_EXIT_SIG:
        QTimeEvt_disarm(&me->tick);
        status_ = Q_HANDLED();
        break;
    case TICK_SIG:
    case START_SIG:
        me->fails = 0U;
        status_ = Q_TRAN(&Sensor_ready);
        break;
    default:
        status_ = Q_SUPER(&QHsm_top);
        break;
    }
    return status_;
}
