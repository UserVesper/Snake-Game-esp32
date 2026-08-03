#include "led_control.h"

LedPattern currentLedPattern = LED_ON;
unsigned long lastLedToggleMs = 0;
unsigned long patternStartMs = 0;
bool ledState = false;

void initLed() {
  pinMode(PINO_LED, OUTPUT);
  ledReady();
}

void setLedPattern(LedPattern pattern) {
  currentLedPattern = pattern;
  patternStartMs = millis();
  if (pattern == LED_OFF) {
    digitalWrite(PINO_LED, HIGH); // Ativo em LOW: HIGH desliga o LED
  } else if (pattern == LED_ON) {
    digitalWrite(PINO_LED, LOW);  // Ativo em LOW: LOW liga o LED
  }
}

void ledReady()    { setLedPattern(LED_ON); }          // Pronto: Aceso fixo
void ledPlaying()  { setLedPattern(LED_OFF); }         // Jogando: Apagado (para não distrair)
void ledPaused()   { setLedPattern(LED_SLOW_BLINK); }  // Pausado: Piscando lento
void ledGameOver() { setLedPattern(LED_FAST_BLINK); }  // Game Over: Piscando rápido

void updateLed() {
  unsigned long now = millis();

  // Limite de 3 segundos para o pisca de Game Over
  if (currentLedPattern == LED_FAST_BLINK) {
    if (now - patternStartMs >= 3000) {
      setLedPattern(LED_OFF);
      return;
    }
  }

  if (currentLedPattern == LED_OFF || currentLedPattern == LED_ON) {
    return;
  }
  
  unsigned long interval = (currentLedPattern == LED_FAST_BLINK) ? 150 : 500;
  
  if (now - lastLedToggleMs >= interval) {
    lastLedToggleMs = now;
    ledState = !ledState;
    digitalWrite(PINO_LED, ledState ? LOW : HIGH);
  }
}
