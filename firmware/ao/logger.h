#ifndef LOGGER_H
#define LOGGER_H

#include "qpc.h"
#include "qequeue.h"

typedef struct {
    QActive  super;
    QTimeEvt poll;
    QEQueue  deferQueue;
    QEvtPtr  deferSto[8];
    uint16_t addr;
    uint8_t  waiting;
} Logger;

extern QActive * const AO_Logger;
void Logger_ctor(void);

#endif /* LOGGER_H */
