#include "console.h"
#include "signals.h"
#include "cmd.h"
#include "bsp.h"
#include "perf.h"
#include "app_tasks.h"

Q_DEFINE_THIS_FILE

static Console l_console;
QActive * const AO_Console = &l_console.super;

static QEvtPtr l_consoleQSto[16];
static StackType_t l_consoleStack[192];

static QState Console_initial(Console * const me, void const * const par);
static QState Console_waiting(Console * const me, QEvt const * const e);

void Console_ctor(void)
{
    Console * const me = &l_console;
    QActive_ctor(&me->super, Q_STATE_CAST(&Console_initial));
    QActive_setAttr(&me->super, TASK_NAME_ATTR, "Cons");
    QActive_start(&me->super,
                  (QPrioSpec)3U,
                  l_consoleQSto, Q_DIM(l_consoleQSto),
                  l_consoleStack, sizeof(l_consoleStack),
                  (void *)0);
}

static QState Console_initial(Console * const me, void const * const par)
{
    (void)me;
    (void)par;
    return Q_TRAN(&Console_waiting);
}

static QState Console_waiting(Console * const me, QEvt const * const e)
{
    QState status_;
    switch (e->sig) {
    case LINE_SIG: {
        LineEvt const *le = Q_EVT_CAST(LineEvt);
        uint32_t t0 = perf_now();
        cmd_handle_line((char *)le->line);
        perf_add(&st_uart_cmd, perf_now() - t0);
        status_ = Q_HANDLED();
        break;
    }
    default:
        status_ = Q_SUPER(&QHsm_top);
        break;
    }
    return status_;
}
