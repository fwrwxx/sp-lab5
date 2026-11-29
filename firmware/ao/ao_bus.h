#ifndef AO_BUS_H
#define AO_BUS_H

#include "qpc.h"
#include "qequeue.h"

typedef struct {
    QActive  super;
    QEQueue  deferQueue;
    QEvtPtr  deferSto[8];
    QTimeEvt recover;
    uint8_t  fails;
} Bus;

extern QActive * const AO_Bus;
void Bus_ctor(void);

#endif /* AO_BUS_H */
