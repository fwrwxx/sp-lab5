#include "controller.h"
#include "signals.h"
#include "capture.h"
#include "app_tasks.h"
#include "perf.h"
#include "bsp.h"
#include "main.h"

Q_DEFINE_THIS_FILE

extern TIM_HandleTypeDef htim3;

static Controller l_controller;
QActive * const AO_Controller = &l_controller.super;

static QEvtPtr l_ctrlQSto[28];
static StackType_t l_ctrlStack[192];
static QEvt const l_capReqEvt = QEVT_INITIALIZER(CAPTURE_REQ_SIG);
static QEvt const l_cancelEvt = QEVT_INITIALIZER(CANCEL_SIG);

static QState Controller_initial(Controller * const me, void const * const par);
static QState Controller_idle(Controller * const me, QEvt const * const e);
static QState Controller_active(Controller * const me, QEvt const * const e);
static QState Controller_streaming(Controller * const me, QEvt const * const e);
static QState Controller_calibrating(Controller * const me, QEvt const * const e);
static QState Controller_operating(Controller * const me, QEvt const * const e);

void Controller_ctor(void)
{
    Controller * const me = &l_controller;
    QActive_ctor(&me->super, Q_STATE_CAST(&Controller_initial));
    QTimeEvt_ctorX(&me->timeout, &me->super, TIMEOUT_SIG, 0U);
    QActive_setAttr(&me->super, TASK_NAME_ATTR, "Ctrl");
    QActive_start(&me->super,
                  (QPrioSpec)4U,
                  l_ctrlQSto, Q_DIM(l_ctrlQSto),
                  l_ctrlStack, sizeof(l_ctrlStack),
                  (void *)0);
}

static QState Controller_initial(Controller * const me, void const * const par)
{
    (void)par;
    me->btn_t0 = 0U;
    QActive_subscribe(&me->super, START_SIG);
    /* SAMPLE_READY йде прямим POST_X від Sensor, не через publish */
    QActive_subscribe(&me->super, ALARM_SIG);
    QActive_subscribe(&me->super, CMD_RESET_SIG);
    return Q_TRAN(&Controller_idle);
}

static QState Controller_idle(Controller * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case START_SIG:
        status_ = Q_TRAN(&Controller_streaming);
        break;
    case BUTTON_SIG:
        me->btn_t0 = perf_now();
        PROBE_BTN_ON();
        status_ = Q_TRAN(&Controller_calibrating);
        break;
    case SAMPLE_READY_SIG:
    case CAPTURE_DONE_SIG:
        /* ігноруємо запізнілі події в idle */
        status_ = Q_HANDLED();
        break;
    default:
        status_ = Q_SUPER(&QHsm_top);
        break;
    }
    return status_;
}

/* Ієрархічний суперстан: спільна реакція на RESET / ALARM */
static QState Controller_active(Controller * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case CMD_RESET_SIG:
        QTimeEvt_disarm(&me->timeout);
        status_ = Q_TRAN(&Controller_idle);
        break;
    case ALARM_SIG:
        uart_puts("CTRL ALARM\r\n");
        status_ = Q_HANDLED();
        break;
    case BUTTON_SIG: {
        me->btn_t0 = perf_now();
        (void)QACTIVE_POST_X(AO_Capture, &l_capReqEvt, 0U, me);
        status_ = Q_TRAN(&Controller_operating);
        break;
    }
    case START_OP_SIG:
        /* вже в active/operating — ігноруємо зайві LONG */
        status_ = Q_HANDLED();
        break;
    default:
        status_ = Q_SUPER(&QHsm_top);
        break;
    }
    return status_;
}

static QState Controller_streaming(Controller * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case Q_ENTRY_SIG:
        status_ = Q_HANDLED();
        break;
    case SAMPLE_READY_SIG: {
        SampleEvt const *se = Q_EVT_CAST(SampleEvt);
        /* Просте керування серво: TIM3 CH1 pulse від ax */
        int32_t pulse = 1500 + (se->ax / 32);
        if (pulse < 500) pulse = 500;
        if (pulse > 2500) pulse = 2500;
        __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, (uint32_t)pulse);
        status_ = Q_HANDLED();
        break;
    }
    case START_OP_SIG: {
        (void)QACTIVE_POST_X(AO_Capture, &l_capReqEvt, 0U, me);
        status_ = Q_TRAN(&Controller_operating);
        break;
    }
    default:
        status_ = Q_SUPER(&Controller_active);
        break;
    }
    return status_;
}

static QState Controller_calibrating(Controller * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case Q_ENTRY_SIG:
        QTimeEvt_armX(&me->timeout, 100U, 0U);
        status_ = Q_HANDLED();
        break;
    case Q_EXIT_SIG:
        QTimeEvt_disarm(&me->timeout);
        status_ = Q_HANDLED();
        break;
    case TIMEOUT_SIG:
    case CALIB_DONE_SIG: {
        uint32_t lat = perf_now() - me->btn_t0;
        perf_add(&st_btn_latency, lat);
        PROBE_BTN_OFF();
        uart_puts("BTN_LATENCY us=");
        uart_put_u32(perf_cycles_to_us(lat));
        uart_puts("\r\n");
        status_ = Q_TRAN(&Controller_streaming);
        break;
    }
    case SAMPLE_READY_SIG:
        status_ = Q_HANDLED(); /* під час калібрування ігноруємо */
        break;
    default:
        status_ = Q_SUPER(&Controller_active);
        break;
    }
    return status_;
}

static QState Controller_operating(Controller * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case Q_ENTRY_SIG:
        QTimeEvt_armX(&me->timeout, 1000U, 0U); /* op timeout 1 с */
        status_ = Q_HANDLED();
        break;
    case Q_EXIT_SIG:
        QTimeEvt_disarm(&me->timeout);
        status_ = Q_HANDLED();
        break;
    case CAPTURE_DONE_SIG: {
        uint32_t lat = perf_now() - me->btn_t0;
        if (me->btn_t0) {
            perf_add(&st_btn_latency, lat);
            PROBE_BTN_OFF();
        }
        status_ = Q_TRAN(&Controller_streaming);
        break;
    }
    case TIMEOUT_SIG:
        (void)QACTIVE_POST_X(AO_Capture, &l_cancelEvt, 0U, me);
        status_ = Q_TRAN(&Controller_streaming);
        break;
    case START_OP_SIG:
        status_ = Q_HANDLED();
        break;
    case SAMPLE_READY_SIG:
        /* під час long-op теж оновлюємо серво — короткий RTC */
        {
            SampleEvt const *se = Q_EVT_CAST(SampleEvt);
            int32_t pulse = 1500 + (se->ax / 32);
            if (pulse < 500) pulse = 500;
            if (pulse > 2500) pulse = 2500;
            __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, (uint32_t)pulse);
        }
        status_ = Q_HANDLED();
        break;
    default:
        status_ = Q_SUPER(&Controller_active);
        break;
    }
    return status_;
}
