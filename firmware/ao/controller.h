#ifndef CONTROLLER_H
#define CONTROLLER_H

#include "qpc.h"

typedef struct {
    QActive  super;
    QTimeEvt timeout;
    uint32_t btn_t0;
} Controller;

extern QActive * const AO_Controller;
void Controller_ctor(void);

#endif /* CONTROLLER_H */
