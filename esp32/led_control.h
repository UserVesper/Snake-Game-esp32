#ifndef LED_CONTROL_H
#define LED_CONTROL_H

#include "config.h"

extern LedPattern currentLedPattern;
extern unsigned long lastLedToggleMs;
extern unsigned long patternStartMs;
extern bool ledState;

void initLed();
void setLedPattern(LedPattern pattern);
void ledReady();
void ledPlaying();
void ledPaused();
void ledGameOver();
void updateLed();

#endif // LED_CONTROL_H
