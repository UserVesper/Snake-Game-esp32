#ifndef BUTTONS_H
#define BUTTONS_H

#include "config.h"

extern unsigned long lastButtonReadMs;

void initButtons();
void readPhysicalButtons();

#endif // BUTTONS_H
