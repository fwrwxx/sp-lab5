#ifndef CONSOLE_H
#define CONSOLE_H

#include "qpc.h"

typedef struct {
    QActive super;
} Console;

extern QActive * const AO_Console;
void Console_ctor(void);

#endif /* CONSOLE_H */
