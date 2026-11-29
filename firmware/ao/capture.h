#ifndef CAPTURE_H
#define CAPTURE_H

#include "qpc.h"

typedef struct {
    QActive  super;
    uint16_t chunksLeft;
    uint32_t t0;
} Capture;

extern QActive * const AO_Capture;
void Capture_ctor(void);

#endif /* CAPTURE_H */
