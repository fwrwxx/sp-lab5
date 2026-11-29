#ifndef SENSOR_H
#define SENSOR_H

#include "qpc.h"

typedef struct {
    QActive  super;
    QTimeEvt tick;
    uint8_t  fails;       /* помилки Bus підряд */
    uint8_t  waitTicks;   /* тіки в waitBus без DONE */
    uint8_t  alarmRaised; /* ALARM уже надіслано (без спаму) */
    uint32_t t_prev;
} Sensor;

extern QActive * const AO_Sensor;
void Sensor_ctor(void);
void Sensor_resetPhase(void);

#endif /* SENSOR_H */
