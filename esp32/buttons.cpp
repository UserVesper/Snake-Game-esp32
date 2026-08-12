#include "buttons.h"
#include "game_logic.h"

unsigned long lastButtonReadMs = 0;

void initButtons() {
  pinMode(BUTTON_UP_PIN, INPUT_PULLUP);
  pinMode(BUTTON_DOWN_PIN, INPUT_PULLUP);
  pinMode(BUTTON_LEFT_PIN, INPUT_PULLUP);
  pinMode(BUTTON_RIGHT_PIN, INPUT_PULLUP);
}

void readPhysicalButtons() {
  unsigned long now = millis();
  if (now - lastButtonReadMs < BUTTON_DEBOUNCE_MS) return;

  if (digitalRead(BUTTON_UP_PIN) == LOW) {
    Serial.println("🔘 [BOTÃO FÍSICO] CIMA (Pino 2)");
    setDirection(DIR_UP);
    lastButtonReadMs = now;
  } else if (digitalRead(BUTTON_DOWN_PIN) == LOW) {
    Serial.println("🔘 [BOTÃO FÍSICO] BAIXO (Pino 3)");
    setDirection(DIR_DOWN);
    lastButtonReadMs = now;
  } else if (digitalRead(BUTTON_LEFT_PIN) == LOW) {
    Serial.println("🔘 [BOTÃO FÍSICO] ESQUERDA (Pino 4)");
    setDirection(DIR_LEFT);
    lastButtonReadMs = now;
  } else if (digitalRead(BUTTON_RIGHT_PIN) == LOW) {
    Serial.println("🔘 [BOTÃO FÍSICO] DIREITA (Pino 5)");
    setDirection(DIR_RIGHT);
    lastButtonReadMs = now;
  }
}
