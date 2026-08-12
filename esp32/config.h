#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ============================================================================
// CONFIGURAÇÃO DO LED (GPIO 8)
// ============================================================================
#define PINO_LED      8   // Pino do LED Built-in do ESP32-C3 Super Mini (ativo em LOW)

// ============================================================================
// CONFIGURAÇÃO DO WI-FI (REDE CRIADA PELO ESP32)
// ============================================================================
const char AP_SSID[]     = "Snake_ESP32_C3";
const char AP_PASSWORD[] = "12345678";

// ============================================================================
// CONFIGURAÇÃO DO PLANO DE FUNDO
// ============================================================================
#define ENABLE_BACKGROUND_IMAGE   1 

// ============================================================================
// PINOS DOS BOTÕES FÍSICOS (OPCIONAIS)
// ============================================================================
const int BUTTON_UP_PIN    = 2;
const int BUTTON_DOWN_PIN  = 3;
const int BUTTON_LEFT_PIN  = 4;
const int BUTTON_RIGHT_PIN = 5;

// ============================================================================
// ESTRUTURAS E VARIÁVEIS DO JOGO
// ============================================================================
const int BOARD_SIZE = 24;
const int MAX_SNAKE_LENGTH = BOARD_SIZE * BOARD_SIZE;
const unsigned long BASE_STEP_MS = 100;
const unsigned long MIN_STEP_MS = 10;
const unsigned long BUTTON_DEBOUNCE_MS = 100;

struct Point {
  int8_t x;
  int8_t y;
};

enum Direction {
  DIR_UP    = 0,
  DIR_DOWN  = 1,
  DIR_LEFT  = 2,
  DIR_RIGHT = 3
};

enum LedPattern {
  LED_OFF,
  LED_ON,
  LED_SLOW_BLINK,
  LED_FAST_BLINK
};

// ============================================================================
// MODO DEBUG — defina 0 para produção (elimina logs Serial com emojis)
// ============================================================================
#define DEBUG 1

// ============================================================================
// VETORES DE DIREÇÃO GLOBAIS — evita redeclarar em cada função
// ============================================================================
// Ordem: UP, DOWN, LEFT, RIGHT  (espelha o enum Direction)
static const int DX[4] = {  0,  0, -1,  1 };
static const int DY[4] = { -1,  1,  0,  0 };

// ============================================================================
// PROTOCOLO BINÁRIO FULL-STATE
// ============================================================================
#define MSG_FULL_STATE  0x01  // Estado completo — enviado na conexão e no re-sync
#define MSG_GAME_EVENT  0x04  // Evento de jogo (4 bytes: tipo + evento + score_lo + score_hi)

// Eventos de jogo (2º byte de MSG_GAME_EVENT)
#define EVT_RESET       0x00
#define EVT_START       0x01
#define EVT_PAUSE       0x02
#define EVT_RESUME      0x03
#define EVT_GAMEOVER    0x04
#define EVT_VICTORY     0x05

#endif // CONFIG_H
