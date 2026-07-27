#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>

// ============================================================================
// CONFIGURAÇÃO DO LED (GPIO 8)
// ============================================================================
#define PINO_LED      8   // Pino do LED Built-in do ESP32-C3 Super Mini (ativo em LOW)

// ============================================================================
// CONFIGURAÇÃO DO WI-FI
// ============================================================================
// Insira as credenciais do seu Wi-Fi residencial/laboratório (2.4 GHz)
const char* WIFI_SSID     = "NOME_DO_SEU_WIFI";
const char* WIFI_PASSWORD = "SENHA_DO_SEU_WIFI";

// Caso o ESP32 não consiga conectar ao Wi-Fi acima, ele cria sua própria rede:
const char* AP_SSID       = "Snake_ESP32_C3";
const char* AP_PASSWORD   = "12345678";

// ============================================================================
// CONFIGURAÇÃO DO PLANO DE FUNDO
// ============================================================================
// Cole sua string base64 ou url('data:image...') entre os parênteses abaixo:
// Deixe vazio para usar a cor de fundo padrão. Padrão: 
const char BACKGROUND_BASE64[] PROGMEM = R"rawliteral()rawliteral";


WebServer server(80);
WebSocketsServer webSocket = WebSocketsServer(81);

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
const unsigned long BASE_STEP_MS = 150;
const unsigned long MIN_STEP_MS = 100;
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

Point snake[MAX_SNAKE_LENGTH];
Point food;
int snakeLength = 4;
int score = 0;
int bestScore = 0;

Direction direction = DIR_RIGHT;
Direction pendingDirection = DIR_RIGHT;

bool gameRunning = false;
bool gamePaused  = false;
bool gameOver    = false;
bool usingSoftAP  = false;

unsigned long lastStepMs       = 0;
unsigned long lastButtonReadMs = 0;
unsigned long lastLinkPrintMs  = 0;

// ============================================================================
// PROTOCOLO DE DELTAS BINÁRIO
// ============================================================================
// Tipos de mensagem (1º byte de cada frame binário)
#define MSG_FULL_STATE  0x01  // Estado completo — enviado na conexão e no re-sync
#define MSG_DELTA_MOVE  0x02  // Cobra andou (2 bytes: tipo + direção)
#define MSG_DELTA_EAT   0x03  // Cobra comeu (4 bytes: tipo + dir + food_x + food_y)
#define MSG_GAME_EVENT  0x04  // Evento de jogo (3 bytes: tipo + evento + score_lo) [score_hi implícito]

// Eventos de jogo (2º byte de MSG_GAME_EVENT)
#define EVT_RESET       0x00
#define EVT_START       0x01
#define EVT_PAUSE       0x02
#define EVT_RESUME      0x03
#define EVT_GAMEOVER    0x04

// Buffer estático para MSG_FULL_STATE — evita malloc/free repetidos que fragmentam a heap.
// Tamanho máximo: 10 bytes de cabeçalho + MAX_SNAKE_LENGTH segmentos * 2 bytes cada.
// (24*24 = 576 segmentos → 10 + 576*2 = 1162 bytes; seguro para a SRAM do ESP32-C3)
static uint8_t s_fullStateBuf[10 + BOARD_SIZE * BOARD_SIZE * 2];

// ============================================================================
// CONTROLE DO LED STATUS (GPIO 8)
// ============================================================================
enum LedPattern {
  LED_OFF,
  LED_ON,
  LED_SLOW_BLINK,
  LED_FAST_BLINK
};

LedPattern currentLedPattern = LED_ON;
unsigned long lastLedToggleMs = 0;
unsigned long patternStartMs = 0;
bool ledState = false;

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

// ============================================================================
// LÓGICA DO JOGO
// ============================================================================

// Forward declarations
void broadcastFullState();
void broadcastFullStateTo(uint8_t clientNum);
void broadcastDeltaMove(Direction dir);
void broadcastDeltaEat(Direction dir);
void broadcastGameEvent(uint8_t evt);

bool samePoint(Point a, Point b) {
  return a.x == b.x && a.y == b.y;
}

bool isOpposite(Direction current, Direction next) {
  return (current == DIR_UP    && next == DIR_DOWN)  ||
         (current == DIR_DOWN  && next == DIR_UP)    ||
         (current == DIR_LEFT  && next == DIR_RIGHT) ||
         (current == DIR_RIGHT && next == DIR_LEFT);
}

bool cellHasSnake(int x, int y) {
  for (int i = 0; i < snakeLength; i++) {
    if (snake[i].x == x && snake[i].y == y) return true;
  }
  return false;
}

void spawnFood() {
  int freeCells = BOARD_SIZE * BOARD_SIZE - snakeLength;
  if (freeCells <= 0) {
    gameOver = true;
    gameRunning = false;
    return;
  }

  int selectedFreeCell = random(freeCells);
  int currentFreeCell = 0;

  for (int y = 0; y < BOARD_SIZE; y++) {
    for (int x = 0; x < BOARD_SIZE; x++) {
      if (!cellHasSnake(x, y)) {
        if (currentFreeCell == selectedFreeCell) {
          food = {static_cast<int8_t>(x), static_cast<int8_t>(y)};
          return;
        }
        currentFreeCell++;
      }
    }
  }
}

void resetGame() {
  int center = BOARD_SIZE / 2;

  snakeLength = 4;
  snake[0] = {static_cast<int8_t>(center),     static_cast<int8_t>(center)};
  snake[1] = {static_cast<int8_t>(center - 1), static_cast<int8_t>(center)};
  snake[2] = {static_cast<int8_t>(center - 2), static_cast<int8_t>(center)};
  snake[3] = {static_cast<int8_t>(center - 3), static_cast<int8_t>(center)};

  direction = DIR_RIGHT;
  pendingDirection = DIR_RIGHT;
  score = 0;
  gameRunning = false;
  gamePaused = false;
  gameOver = false;
  lastStepMs = millis();

  spawnFood();
  ledReady();
  broadcastGameEvent(EVT_RESET);
  broadcastFullState(); // Após reset, re-sincroniza todos os clientes
}

void startGame() {
  if (gameOver) resetGame();
  gameRunning = true;
  gamePaused = false;
  ledPlaying();
  broadcastGameEvent(EVT_START);
}

void pauseGame() {
  if (!gameRunning || gameOver) return;
  gamePaused = !gamePaused;
  if (gamePaused) {
    ledPaused();
    broadcastGameEvent(EVT_PAUSE);
  } else {
    ledPlaying();
    lastStepMs = millis();
    broadcastGameEvent(EVT_RESUME);
  }
}

void setDirection(Direction next) {
  if (gameOver || isOpposite(direction, next)) return;
  pendingDirection = next;
  if (!gameRunning) startGame();
}

unsigned long currentStepMs() {
  unsigned long speedUp = static_cast<unsigned long>(score) * 4;
  if (BASE_STEP_MS <= MIN_STEP_MS + speedUp) return MIN_STEP_MS;
  return BASE_STEP_MS - speedUp;
}

void finishGame() {
  gameRunning = false;
  gamePaused = false;
  gameOver = true;
  if (score > bestScore) bestScore = score;
  ledGameOver();
  broadcastGameEvent(EVT_GAMEOVER);
}

bool hitSelf(Point next, bool ateFood) {
  int limit = ateFood ? snakeLength : snakeLength - 1;
  for (int i = 0; i < limit; i++) {
    if (samePoint(snake[i], next)) return true;
  }
  return false;
}

void updateGame() {
  if (!gameRunning || gamePaused || gameOver) return;

  unsigned long now = millis();
  if (now - lastStepMs < currentStepMs()) return;
  lastStepMs = now;

  direction = pendingDirection;

  Point next = snake[0];
  if (direction == DIR_UP)         next.y--;
  else if (direction == DIR_DOWN)  next.y++;
  else if (direction == DIR_LEFT)  next.x--;
  else if (direction == DIR_RIGHT) next.x++;

  bool ateFood = samePoint(next, food);

  if (next.x < 0 || next.x >= BOARD_SIZE ||
      next.y < 0 || next.y >= BOARD_SIZE ||
      hitSelf(next, ateFood)) {
    finishGame();
    return;
  }

  if (ateFood && snakeLength < MAX_SNAKE_LENGTH) {
    snakeLength++;
    score++;
  }

  for (int i = snakeLength - 1; i > 0; i--) {
    snake[i] = snake[i - 1];
  }
  snake[0] = next;

  if (ateFood) {
    spawnFood();
    broadcastDeltaEat(direction);  // 4 bytes: inclui nova posição da comida
  } else {
    broadcastDeltaMove(direction); // 2 bytes: apenas a direção
  }
}

void readPhysicalButtons() {
  unsigned long now = millis();
  if (now - lastButtonReadMs < BUTTON_DEBOUNCE_MS) return;

  if (digitalRead(BUTTON_UP_PIN) == LOW) {
    setDirection(DIR_UP);
    lastButtonReadMs = now;
  } else if (digitalRead(BUTTON_DOWN_PIN) == LOW) {
    setDirection(DIR_DOWN);
    lastButtonReadMs = now;
  } else if (digitalRead(BUTTON_LEFT_PIN) == LOW) {
    setDirection(DIR_LEFT);
    lastButtonReadMs = now;
  } else if (digitalRead(BUTTON_RIGHT_PIN) == LOW) {
    setDirection(DIR_RIGHT);
    lastButtonReadMs = now;
  }
}

// ============================================================================
// WIFI E CONEXÃO
// ============================================================================
void startSoftAP() {
  WiFi.mode(WIFI_AP);
  if (strlen(AP_PASSWORD) == 0) {
    WiFi.softAP(AP_SSID);
  } else {
    WiFi.softAP(AP_SSID, AP_PASSWORD);
  }
  usingSoftAP = true;

  Serial.println("\nNão foi possível conectar ao Wi-Fi configurado.");
  Serial.println("Modo Access Point iniciado.");
  Serial.print("SSID: "); Serial.println(AP_SSID);
  Serial.print("Senha: "); Serial.println(AP_PASSWORD);
  Serial.print("IP do AP: "); Serial.println(WiFi.softAPIP());
}

void connectToWiFiOrStartAP() {
  usingSoftAP = false;
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Conectando ao Wi-Fi: ");
  Serial.println(WIFI_SSID);

  unsigned long startAttemptTime = millis();
  const unsigned long WIFI_TIMEOUT_MS = 20000;

  while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < WIFI_TIMEOUT_MS) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi conectado com sucesso.");
    Serial.print("IP: "); Serial.println(WiFi.localIP());
  } else {
    startSoftAP();
  }
}

void printAccessLinks() {
  Serial.println("\n===== SNAKE ESP32 =====");
  if (usingSoftAP) {
    Serial.print("Rede criada pelo ESP32: "); Serial.println(AP_SSID);
    Serial.print("Acesse: http://"); Serial.println(WiFi.softAPIP());
  } else {
    Serial.print("Wi-Fi conectado: "); Serial.println(WiFi.SSID());
    Serial.print("Acesse: http://"); Serial.println(WiFi.localIP());
  }
  Serial.println("=======================\n");
}

// ============================================================================
// PÁGINA WEB EMBUTIDA (INTERFACE)
// ============================================================================
const char HTML_PAGE[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="pt-BR">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no, viewport-fit=cover">
  <title>ESP32 Snake Game</title>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; }
    html, body {
      width: 100%; height: 100%; height: 100dvh;
      overflow: hidden; touch-action: none; overscroll-behavior: none;
      background: #0f172a; color: #f8fafc; font-family: system-ui, -apple-system, sans-serif;
    }
    body {
      display: flex; align-items: center; justify-content: center;
    }
    .app {
      width: 100%; max-width: 460px; height: 100%; height: 100dvh;
      display: flex; flex-direction: column; justify-content: space-between;
      align-items: center; padding: 10px 12px; gap: 6px;
    }
    .header {
      width: 100%; display: flex; justify-content: space-between; align-items: center; flex-shrink: 0;
    }
    .title h1 { font-size: 1.25rem; color: #38bdf8; font-weight: 700; }
    .stats { display: flex; gap: 8px; font-size: 0.85rem; }
    .stats div { background: #1e293b; padding: 4px 10px; border-radius: 8px; border: 1px solid #334155; }
    
    .board-wrapper {
      width: 100%; flex: 1 1 auto; display: flex; align-items: center; justify-content: center;
      min-height: 0; position: relative; width: 100%;
    }
    .board-container {
      position: relative; width: 100%; max-width: 100%; aspect-ratio: 1; max-height: 100%;
      background: #020617; border-radius: 12px; border: 2px solid #334155; overflow: hidden; margin: auto;
    }
    canvas { width: 100%; height: 100%; display: block; }
    .overlay {
      position: absolute; inset: 0; background: rgba(15, 23, 42, 0.85); backdrop-filter: blur(4px);
      display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 8px; text-align: center; padding: 12px;
    }
    .overlay.hidden { display: none; }
    
    .btn-group {
      width: 100%; display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px; flex-shrink: 0;
    }
    button {
      background: #1e293b; color: #f8fafc; border: 1px solid #334155; padding: 8px 12px; border-radius: 8px;
      font-size: 0.85rem; font-weight: 600; cursor: pointer; user-select: none; touch-action: manipulation;
    }
    button:active { background: #334155; transform: scale(0.97); }
    .btn-primary { background: #0284c7; border-color: #0369a1; }
    
    .dpad {
      display: grid;
      grid-template-columns: repeat(3, 1fr);
      grid-template-rows: repeat(3, 1fr);
      gap: 4px;
      width: 160px;
      height: 160px;
      flex-shrink: 0;
      margin: 0 auto;
      padding: 6px;
      background: #090d16;
      border: 2px solid #334155;
      border-radius: 50%;
      box-shadow: inset 0 2px 8px rgba(0, 0, 0, 0.6), 0 4px 12px rgba(0, 0, 0, 0.4);
      user-select: none;
      -webkit-user-select: none;
      touch-action: manipulation;
    }
    @media (hover: hover) and (pointer: fine) {
      .dpad { display: none !important; }
      .app { max-width: 520px; padding: 16px; gap: 12px; }
    }
    @media (pointer: coarse), (hover: none) {
      @media (min-height: 700px) {
        .dpad { width: 180px; height: 180px; }
        .app { padding: 14px 16px; gap: 10px; }
        button { padding: 10px 14px; font-size: 0.9rem; }
      }
    }
    .dbtn {
      background: #1e293b;
      color: #38bdf8;
      border: 1px solid #334155;
      padding: 0;
      display: flex;
      align-items: center;
      justify-content: center;
      cursor: pointer;
      outline: none;
      transition: all 0.1s ease;
      box-shadow: 0 3px 5px rgba(0, 0, 0, 0.25);
    }
    .dbtn:hover {
      background: #0284c7;
      color: #ffffff;
      border-color: #38bdf8;
      box-shadow: 0 0 12px rgba(56, 189, 248, 0.5);
    }
    .dbtn:active, .dbtn.active {
      background: #0369a1;
      color: #ffffff;
      transform: scale(0.92);
      border-color: #7de8ff;
      box-shadow: inset 0 2px 4px rgba(0, 0, 0, 0.4), 0 0 15px rgba(56, 189, 248, 0.8);
    }
    .dbtn svg {
      pointer-events: none;
      transition: transform 0.1s ease;
    }
    .dbtn:active svg, .dbtn.active svg {
      transform: scale(1.15);
    }
    .dpad .up {
      grid-column: 2; grid-row: 1; border-radius: 12px 12px 4px 4px;
    }
    .dpad .left {
      grid-column: 1; grid-row: 2; border-radius: 12px 4px 4px 12px;
    }
    .dpad .right {
      grid-column: 3; grid-row: 2; border-radius: 4px 12px 12px 4px;
    }
    .dpad .down {
      grid-column: 2; grid-row: 3; border-radius: 4px 4px 12px 12px;
    }
    .dpad-center {
      grid-column: 2; grid-row: 2; display: flex; align-items: center; justify-content: center;
      background: #0f172a; border: 1px solid #1e293b; border-radius: 6px;
    }
    .dpad-pivot {
      width: 12px; height: 12px; background: radial-gradient(circle, #38bdf8 0%, #0f172a 75%);
      border-radius: 50%; opacity: 0.7;
    }
  </style>
</head>
<body>
  <div class="app">
    <div class="header">
      <div class="title">
        <h1>ESP32 Snake</h1>
      </div>
      <div class="stats">
        <div>Pontos: <strong id="score">0</strong></div>
        <div>Recorde: <strong id="best">0</strong></div>
      </div>
    </div>
    <div class="board-wrapper">
      <div class="board-container">
        <canvas id="canvas" width="480" height="480"></canvas>
        <div id="overlay" class="overlay">
          <h2 id="ovTitle">Snake Game</h2>
          <p id="ovSub">Pressione Iniciar para jogar</p>
        </div>
      </div>
    </div>
    <div class="btn-group">
      <button class="btn-primary" onclick="sendControl('start')">Iniciar</button>
      <button onclick="sendControl('pause')">Pausar</button>
      <button onclick="sendControl('restart')">Reiniciar</button>
    </div>
    <div class="dpad" aria-label="Controles direcionais">
      <button class="dbtn up" id="btnUp" aria-label="Cima">
        <svg viewBox="0 0 24 24" width="24" height="24" fill="currentColor"><path d="M12 4l-9 11h18z"/></svg>
      </button>
      <button class="dbtn left" id="btnLeft" aria-label="Esquerda">
        <svg viewBox="0 0 24 24" width="24" height="24" fill="currentColor"><path d="M4 12l11-9v18z"/></svg>
      </button>
      <div class="dpad-center"><div class="dpad-pivot"></div></div>
      <button class="dbtn right" id="btnRight" aria-label="Direita">
        <svg viewBox="0 0 24 24" width="24" height="24" fill="currentColor"><path d="M20 12l-11 9V3z"/></svg>
      </button>
      <button class="dbtn down" id="btnDown" aria-label="Baixo">
        <svg viewBox="0 0 24 24" width="24" height="24" fill="currentColor"><path d="M12 20l9-11H3z"/></svg>
      </button>
    </div>
  </div>

  <script>
    // =========================================================================
    // CONSTANTES E ESTADO LOCAL
    // =========================================================================
    const canvas  = document.getElementById('canvas');
    const ctx     = canvas.getContext('2d');
    const BOARD   = 24;
    const CS      = canvas.width / BOARD;

    // Tipos de mensagem (espelham os #define do ESP32)
    const MSG_FULL_STATE = 0x01;
    const MSG_DELTA_MOVE = 0x02;
    const MSG_DELTA_EAT  = 0x03;
    const MSG_GAME_EVENT = 0x04;

    // Eventos de jogo
    const EVT_RESET    = 0x00;
    const EVT_START    = 0x01;
    const EVT_PAUSE    = 0x02;
    const EVT_RESUME   = 0x03;
    const EVT_GAMEOVER = 0x04;

    // Mapeamento: valor numérico → vetor de deslocamento
    const DIR_VEC = [
      { x: 0, y: -1 },  // 0 = UP
      { x: 0, y:  1 },  // 1 = DOWN
      { x:-1, y:  0 },  // 2 = LEFT
      { x: 1, y:  0 },  // 3 = RIGHT
    ];

    // Estado local do jogo (mantido e simulado no cliente)
    let snake       = [];
    let food        = { x: 0, y: 0 };
    let direction   = 3; // DIR_RIGHT
    let score       = 0;
    let bestScore   = 0;
    let gameRunning = false;
    let gamePaused  = false;
    let gameOver    = false;

    let foodPhase   = 0;
    let ws;

    // =========================================================================
    // WEBSOCKET — PROTOCOLO BINÁRIO
    // =========================================================================
    function initWebSocket() {
      ws = new WebSocket('ws://' + location.hostname + ':81/');
      ws.binaryType = 'arraybuffer'; // Receber como ArrayBuffer, não Blob

      ws.onopen  = () => { console.log('[WS] Conectado'); };
      ws.onclose = () => { console.log('[WS] Desconectado. Reconectando em 2s...'); setTimeout(initWebSocket, 2000); };
      ws.onerror = (e) => { console.error('[WS] Erro:', e); };

      ws.onmessage = (event) => {
        try {
          const buf = event.data;
          if (!(buf instanceof ArrayBuffer)) return;
          const view = new DataView(buf);
          if (view.byteLength < 1) return;
          const type = view.getUint8(0);

          if (type === MSG_FULL_STATE) {
            parseFullState(view);
          } else if (type === MSG_DELTA_MOVE) {
            parseDeltaMove(view);
          } else if (type === MSG_DELTA_EAT) {
            parseDeltaEat(view);
          } else if (type === MSG_GAME_EVENT) {
            parseGameEvent(view);
          }

          drawBoard();
        } catch (err) {
          console.error('[WS Error] Falha ao processar mensagem, solicitando sync:', err);
          requestSync();
        }
      };
    }

    // MSG_FULL_STATE: [0x01][flags][score_lo][score_hi][best_lo][best_hi][food_x][food_y][len_lo][len_hi] + len*2 bytes de cobra
    // flags: bit0=gameRunning, bit1=gamePaused, bit2=gameOver, bits3-4=direction
    function parseFullState(view) {
      if (view.byteLength < 10) return;
      const flags  = view.getUint8(1);
      gameRunning  = !!(flags & 0x01);
      gamePaused   = !!(flags & 0x02);
      gameOver     = !!(flags & 0x04);
      direction    = (flags >> 3) & 0x03;
      score        = view.getUint8(2) | (view.getUint8(3) << 8);
      bestScore    = view.getUint8(4) | (view.getUint8(5) << 8);
      food.x       = view.getInt8(6);
      food.y       = view.getInt8(7);
      const len    = view.getUint8(8) | (view.getUint8(9) << 8);
      if (view.byteLength < 10 + len * 2) return;
      snake        = [];
      for (let i = 0; i < len; i++) {
        snake.push({ x: view.getInt8(10 + i * 2), y: view.getInt8(11 + i * 2) });
      }
      updateHUD();
      updateOverlay();
    }

    // MSG_DELTA_MOVE: [0x02][dir] — cobra andou sem comer
    function parseDeltaMove(view) {
      if (!gameRunning || gamePaused || gameOver) return;
      if (view.byteLength < 2) return;
      direction = view.getUint8(1);
      const d   = DIR_VEC[direction];
      if (!d || !snake || snake.length === 0) {
        requestSync();
        return;
      }
      const head = snake[0];
      snake.unshift({ x: head.x + d.x, y: head.y + d.y });
      snake.pop(); // Remove rabo
    }

    // MSG_DELTA_EAT: [0x03][dir][food_x][food_y] — cobra comeu, inclui nova posição da comida
    function parseDeltaEat(view) {
      if (!gameRunning || gamePaused || gameOver) return;
      if (view.byteLength < 4) return;
      direction  = view.getUint8(1);
      const d    = DIR_VEC[direction];
      if (!d || !snake || snake.length === 0) {
        requestSync();
        return;
      }
      const head = snake[0];
      snake.unshift({ x: head.x + d.x, y: head.y + d.y });
      food.x = view.getInt8(2);
      food.y = view.getInt8(3);
      score++;
      updateHUD();
    }

    // MSG_GAME_EVENT: [0x04][event][score_lo] 
    // Para GAMEOVER, score_lo é o score final; para outros eventos apenas atualiza estado
    function parseGameEvent(view) {
      const evt      = view.getUint8(1);
      const scoreLo  = view.getUint8(2);

      if (evt === EVT_RESET) {
        gameRunning = false; gamePaused = false; gameOver = false;
        score = 0;
        // Após reset, um MSG_FULL_STATE vem logo em seguida com o estado completo
      } else if (evt === EVT_START) {
        gameRunning = true; gamePaused = false; gameOver = false;
      } else if (evt === EVT_PAUSE) {
        gamePaused = true;
      } else if (evt === EVT_RESUME) {
        gamePaused = false;
      } else if (evt === EVT_GAMEOVER) {
        gameRunning = false; gameOver = true;
        score = scoreLo; // score final (assume < 256; ok para a maioria dos jogos)
        if (score > bestScore) bestScore = score;
      }

      updateHUD();
      updateOverlay();
    }

    // =========================================================================
    // ENVIO DE COMANDOS AO ESP32 (texto simples — mesma API anterior)
    // =========================================================================
    function sendDir(dir)   { if (ws && ws.readyState === WebSocket.OPEN) ws.send('dir:' + dir); }
    function sendControl(a) { if (ws && ws.readyState === WebSocket.OPEN) ws.send('action:' + a); }

    // Solicita re-sincronização completa ao ESP32
    function requestSync() { if (ws && ws.readyState === WebSocket.OPEN) ws.send('sync'); }

    // =========================================================================
    // HUD E OVERLAY
    // =========================================================================
    function updateHUD() {
      document.getElementById('score').textContent = score;
      document.getElementById('best').textContent  = bestScore;
    }

    function updateOverlay() {
      const overlay   = document.getElementById('overlay');
      const isDesktop = window.matchMedia('(hover: hover) and (pointer: fine)').matches;
      if (gameOver) {
        overlay.classList.remove('hidden');
        document.getElementById('ovTitle').textContent = 'GAME OVER';
        document.getElementById('ovSub').textContent   = 'Pontuacao final: ' + score;
      } else if (gamePaused) {
        overlay.classList.remove('hidden');
        document.getElementById('ovTitle').textContent = 'PAUSADO';
        document.getElementById('ovSub').textContent   = isDesktop ? 'Pressione P ou clique em Pausar para continuar' : 'Toque em Pausar para continuar';
      } else if (!gameRunning) {
        overlay.classList.remove('hidden');
        document.getElementById('ovTitle').textContent = 'SNAKE';
        document.getElementById('ovSub').textContent   = isDesktop ? 'Setas/WASD: Mover | Espaco: Iniciar | P: Pausar | R: Reiniciar' : 'Use as setas na tela e os botoes abaixo para jogar';
      } else {
        overlay.classList.add('hidden');
      }
    }

    // =========================================================================
    // RENDERIZAÇÃO
    // =========================================================================
    function drawBoard() {
      ctx.clearRect(0, 0, canvas.width, canvas.height);

      // Fundo semi-transparente para preservar a imagem de fundo
      ctx.fillStyle = 'rgba(2, 9, 23, 0.72)';
      ctx.fillRect(0, 0, canvas.width, canvas.height);

      // ── GRADE DETALHADA ──────────────────────────────────────────────────────
      ctx.lineWidth = 0.4;
      for (let i = 0; i <= BOARD; i++) {
        const alpha = (i % 4 === 0) ? 0.10 : 0.035;
        ctx.strokeStyle = `rgba(56,189,248,${alpha})`;
        ctx.beginPath(); ctx.moveTo(i*CS, 0); ctx.lineTo(i*CS, canvas.height); ctx.stroke();
        ctx.beginPath(); ctx.moveTo(0, i*CS); ctx.lineTo(canvas.width, i*CS); ctx.stroke();
      }
      // Pontos brilhantes nas intersecções
      for (let r = 0; r <= BOARD; r++) {
        for (let c = 0; c <= BOARD; c++) {
          const major = (r % 4 === 0 && c % 4 === 0);
          ctx.fillStyle = major ? 'rgba(56,189,248,0.18)' : 'rgba(56,189,248,0.05)';
          ctx.beginPath();
          ctx.arc(c*CS, r*CS, major ? 1.4 : 0.7, 0, Math.PI*2);
          ctx.fill();
        }
      }

      if (snake.length === 0) return;

      // ── COMIDA — brilho pulsante neon ────────────────────────────────────────
      foodPhase = (foodPhase + 0.07) % (Math.PI * 2);
      const pulse = Math.sin(foodPhase);
      const fx = (food.x + 0.5) * CS;
      const fy = (food.y + 0.5) * CS;
      const fr = CS * 0.35 + pulse * 1.2;
      ctx.save();
      ctx.shadowColor = '#ff2d55'; ctx.shadowBlur = 18 + 8*pulse;
      ctx.fillStyle = `hsl(${345 + 10*pulse}, 100%, 60%)`;
      ctx.beginPath(); ctx.arc(fx, fy, fr, 0, Math.PI*2); ctx.fill();
      ctx.shadowBlur = 0;
      ctx.fillStyle = 'rgba(255,200,200,0.5)';
      ctx.beginPath(); ctx.arc(fx - fr*0.3, fy - fr*0.3, fr*0.3, 0, Math.PI*2); ctx.fill();
      ctx.fillStyle = 'rgba(255,255,255,0.25)';
      ctx.beginPath(); ctx.arc(fx - fr*0.15, fy - fr*0.15, fr*0.18, 0, Math.PI*2); ctx.fill();
      ctx.restore();

      // ── COBRA ────────────────────────────────────────────────────────────────
      const head = snake[0];
      const neck = snake.length > 1 ? snake[1] : { x: head.x - 1, y: head.y };
      const dx = head.x - neck.x;
      const dy = head.y - neck.y;
      const angle = Math.atan2(dy, dx);

      // CORPO
      for (let i = snake.length - 1; i >= 1; i--) {
        const pt  = snake[i];
        const px  = pt.x * CS + 1;
        const py  = pt.y * CS + 1;
        const w   = CS - 2;
        const t   = 1 - i / snake.length;
        const rad = w * (0.25 + 0.12 * t);

        ctx.save();
        ctx.shadowColor = 'rgba(56,189,248,0.45)';
        ctx.shadowBlur  = 4 + 5 * t;

        const g = ctx.createLinearGradient(px, py, px + w, py + w);
        g.addColorStop(0, `rgba(${7 + 30*t}, ${80 + 80*t}, ${180 + 20*t}, 0.95)`);
        g.addColorStop(1, `rgba(${2 + 10*t}, ${50 + 60*t}, ${140 + 20*t}, 0.8)`);
        ctx.fillStyle = g;

        ctx.beginPath();
        if (ctx.roundRect) { ctx.roundRect(px, py, w, w, rad); } else { ctx.rect(px, py, w, w); }
        ctx.fill();

        ctx.strokeStyle = `rgba(56,189,248,${0.06 + 0.08*t})`;
        ctx.lineWidth = 0.6;
        ctx.beginPath(); ctx.moveTo(px + w*0.5, py + w*0.15); ctx.lineTo(px + w*0.5, py + w*0.85); ctx.stroke();
        ctx.beginPath(); ctx.moveTo(px + w*0.15, py + w*0.5); ctx.lineTo(px + w*0.85, py + w*0.5); ctx.stroke();

        ctx.restore();
      }

      // CABEÇA
      const hx  = head.x * CS;
      const hy  = head.y * CS;
      const hw  = CS;

      ctx.save();
      ctx.translate(hx + hw/2, hy + hw/2);
      ctx.rotate(angle);

      ctx.shadowColor = '#38bdf8'; ctx.shadowBlur = 18;
      const hg = ctx.createLinearGradient(-hw/2, -hw/2, hw/2, hw/2);
      hg.addColorStop(0, '#7de8ff');
      hg.addColorStop(0.5, '#38bdf8');
      hg.addColorStop(1, '#0284c7');
      ctx.fillStyle = hg;
      const hr = hw * 0.38;
      ctx.beginPath();
      if (ctx.roundRect) { ctx.roundRect(-hw/2 + 1, -hw/2 + 1, hw - 2, hw - 2, [hr*0.6, hr, hr, hr*0.6]); }
      else { ctx.rect(-hw/2 + 1, -hw/2 + 1, hw - 2, hw - 2); }
      ctx.fill();

      ctx.shadowBlur = 8;
      ctx.fillStyle = '#a5f3fc';
      ctx.beginPath(); ctx.ellipse(hw/2 - hw*0.12, 0, hw*0.18, hw*0.26, 0, 0, Math.PI*2); ctx.fill();

      ctx.shadowBlur = 10; ctx.shadowColor = '#fff';
      ctx.fillStyle = '#ffffff';
      [[-1, -0.25], [-1, 0.25]].forEach(([ex, ey]) => {
        const eyeX = hw * ex * 0.12;
        const eyeY = hw * ey;
        ctx.beginPath(); ctx.arc(eyeX, eyeY, hw * 0.13, 0, Math.PI*2); ctx.fill();
        ctx.fillStyle = '#0a0a1a'; ctx.shadowBlur = 0;
        ctx.beginPath(); ctx.arc(eyeX + hw*0.02, eyeY, hw*0.07, 0, Math.PI*2); ctx.fill();
        ctx.fillStyle = 'rgba(255,255,255,0.7)';
        ctx.beginPath(); ctx.arc(eyeX, eyeY - hw*0.04, hw*0.03, 0, Math.PI*2); ctx.fill();
        ctx.fillStyle = '#ffffff'; ctx.shadowColor = '#fff'; ctx.shadowBlur = 10;
      });

      if (Math.sin(foodPhase * 3) > -0.3) {
        ctx.shadowColor = '#e040fb'; ctx.shadowBlur = 8;
        ctx.strokeStyle = '#f0abfc'; ctx.lineWidth = 1.5; ctx.lineCap = 'round';
        const tongueBase = hw/2 - hw*0.04;
        const tongueLen  = hw * 0.28;
        ctx.beginPath(); ctx.moveTo(tongueBase, 0); ctx.lineTo(tongueBase + tongueLen*0.6, 0); ctx.stroke();
        ctx.beginPath(); ctx.moveTo(tongueBase + tongueLen*0.6, 0); ctx.lineTo(tongueBase + tongueLen, -hw*0.12); ctx.stroke();
        ctx.beginPath(); ctx.moveTo(tongueBase + tongueLen*0.6, 0); ctx.lineTo(tongueBase + tongueLen,  hw*0.12); ctx.stroke();
      }

      ctx.restore();
    }

    // =========================================================================
    // CONTROLES
    // =========================================================================
    function bindDpad() {
      const dirs = [
        { id: 'btnUp', dir: 'up' },
        { id: 'btnLeft', dir: 'left' },
        { id: 'btnRight', dir: 'right' },
        { id: 'btnDown', dir: 'down' }
      ];
      dirs.forEach(item => {
        const el = document.getElementById(item.id);
        if (!el) return;
        const trigger = (e) => {
          e.preventDefault();
          el.classList.add('active');
          sendDir(item.dir);
          setTimeout(() => el.classList.remove('active'), 120);
        };
        el.addEventListener('pointerdown', trigger);
        el.addEventListener('click', (e) => {
          if (e.pointerType === 'mouse') { trigger(e); }
        });
      });
    }

    document.addEventListener('keydown', (e) => {
      const keys = { ArrowUp:'up', KeyW:'up', ArrowDown:'down', KeyS:'down', ArrowLeft:'left', KeyA:'left', ArrowRight:'right', KeyD:'right' };
      if (keys[e.code]) { e.preventDefault(); sendDir(keys[e.code]); }
      if (e.code === 'Space') {
        e.preventDefault();
        if (gameRunning && !gameOver) {
          sendControl('pause');
        } else {
          sendControl('start');
        }
      }
      if (e.code === 'KeyP')  sendControl('pause');
      if (e.code === 'KeyR')  sendControl('restart');
    });

    // Aplica imagem de fundo ao board-container via /bg
    fetch('/bg').then(r => r.text()).then(bg => {
      bg = bg.trim();
      if (bg.length > 10) {
        if (!bg.startsWith('url')) bg = `url("${bg}")`;
        const bc = document.querySelector('.board-container');
        bc.style.backgroundImage    = bg;
        bc.style.backgroundSize     = 'cover';
        bc.style.backgroundPosition = 'center';
      }
    }).catch(()=>{});

    // Loop de animação local — mantém a comida pulsando mesmo sem mensagens
    function animLoop() {
      if (gameRunning && !gamePaused && !gameOver && snake.length > 0) {
        foodPhase = (foodPhase + 0.07) % (Math.PI * 2);
        drawBoard();
      }
      requestAnimationFrame(animLoop);
    }

    document.addEventListener('visibilitychange', () => {
      if (document.hidden) {
        if (gameRunning && !gamePaused) sendControl('pause');
      } else {
        requestSync();
      }
    });

    initWebSocket();
    bindDpad();
    requestAnimationFrame(animLoop);
  </script>
</body>
</html>
)rawliteral";

// ============================================================================
// WEBSOCKET — FUNÇÕES DE BROADCAST BINÁRIO
// ============================================================================

// Envia o estado completo em formato binário compacto para TODOS os clientes.
// Formato: [0x01][flags][score_lo][score_hi][best_lo][best_hi][food_x][food_y][len_lo][len_hi] + len*2 bytes
// flags: bit0=gameRunning, bit1=gamePaused, bit2=gameOver, bits3-4=direction
void broadcastFullState() {
  // Usa buffer estático — sem malloc/free, sem risco de fragmentação de heap.
  size_t bufLen = 10 + (size_t)snakeLength * 2;

  uint8_t flags = (gameRunning ? 0x01 : 0) |
                  (gamePaused  ? 0x02 : 0) |
                  (gameOver    ? 0x04 : 0) |
                  ((uint8_t)direction << 3);

  s_fullStateBuf[0] = MSG_FULL_STATE;
  s_fullStateBuf[1] = flags;
  s_fullStateBuf[2] = (uint8_t)(score & 0xFF);
  s_fullStateBuf[3] = (uint8_t)((score >> 8) & 0xFF);
  s_fullStateBuf[4] = (uint8_t)(bestScore & 0xFF);
  s_fullStateBuf[5] = (uint8_t)((bestScore >> 8) & 0xFF);
  s_fullStateBuf[6] = (int8_t)food.x;
  s_fullStateBuf[7] = (int8_t)food.y;
  s_fullStateBuf[8] = (uint8_t)(snakeLength & 0xFF);
  s_fullStateBuf[9] = (uint8_t)((snakeLength >> 8) & 0xFF);

  for (int i = 0; i < snakeLength; i++) {
    s_fullStateBuf[10 + i * 2]     = (int8_t)snake[i].x;
    s_fullStateBuf[10 + i * 2 + 1] = (int8_t)snake[i].y;
  }

  webSocket.broadcastBIN(s_fullStateBuf, bufLen);
}

// Envia estado completo apenas para um cliente específico (ao conectar / re-sync).
void broadcastFullStateTo(uint8_t clientNum) {
  // Reutiliza o mesmo buffer estático — seguro pois o loop principal é single-threaded.
  size_t bufLen = 10 + (size_t)snakeLength * 2;

  uint8_t flags = (gameRunning ? 0x01 : 0) |
                  (gamePaused  ? 0x02 : 0) |
                  (gameOver    ? 0x04 : 0) |
                  ((uint8_t)direction << 3);

  s_fullStateBuf[0] = MSG_FULL_STATE;
  s_fullStateBuf[1] = flags;
  s_fullStateBuf[2] = (uint8_t)(score & 0xFF);
  s_fullStateBuf[3] = (uint8_t)((score >> 8) & 0xFF);
  s_fullStateBuf[4] = (uint8_t)(bestScore & 0xFF);
  s_fullStateBuf[5] = (uint8_t)((bestScore >> 8) & 0xFF);
  s_fullStateBuf[6] = (int8_t)food.x;
  s_fullStateBuf[7] = (int8_t)food.y;
  s_fullStateBuf[8] = (uint8_t)(snakeLength & 0xFF);
  s_fullStateBuf[9] = (uint8_t)((snakeLength >> 8) & 0xFF);

  for (int i = 0; i < snakeLength; i++) {
    s_fullStateBuf[10 + i * 2]     = (int8_t)snake[i].x;
    s_fullStateBuf[10 + i * 2 + 1] = (int8_t)snake[i].y;
  }

  webSocket.sendBIN(clientNum, s_fullStateBuf, bufLen);
}

// Delta: cobra andou sem comer. Apenas 2 bytes.
void broadcastDeltaMove(Direction dir) {
  if (webSocket.connectedClients() == 0 || ESP.getFreeHeap() < 20000) return;
  uint8_t buf[2];
  buf[0] = MSG_DELTA_MOVE;
  buf[1] = (uint8_t)dir;
  webSocket.broadcastBIN(buf, 2);
}

// Delta: cobra comeu. 4 bytes (inclui nova posição da comida).
void broadcastDeltaEat(Direction dir) {
  if (webSocket.connectedClients() == 0 || ESP.getFreeHeap() < 20000) return;
  uint8_t buf[4];
  buf[0] = MSG_DELTA_EAT;
  buf[1] = (uint8_t)dir;
  buf[2] = (int8_t)food.x;
  buf[3] = (int8_t)food.y;
  webSocket.broadcastBIN(buf, 4);
}

// Evento de jogo. 3 bytes.
void broadcastGameEvent(uint8_t evt) {
  uint8_t buf[3];
  buf[0] = MSG_GAME_EVENT;
  buf[1] = evt;
  buf[2] = (uint8_t)(score & 0xFF);
  webSocket.broadcastBIN(buf, 3);
}

// ============================================================================
// WEBSOCKET — HANDLER DE EVENTOS
// ============================================================================
void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  if (type == WStype_CONNECTED) {
    // Novo cliente conectado: envia o estado completo apenas para ele
    broadcastFullStateTo(num);

  } else if (type == WStype_TEXT) {
    // Comandos de controle chegam como texto (compatibilidade mantida)
    char* text = (char*)payload;

    if (strncmp(text, "dir:", 4) == 0) {
      char* dir = text + 4;
      if (strcmp(dir, "up") == 0)         setDirection(DIR_UP);
      else if (strcmp(dir, "down") == 0)  setDirection(DIR_DOWN);
      else if (strcmp(dir, "left") == 0)  setDirection(DIR_LEFT);
      else if (strcmp(dir, "right") == 0) setDirection(DIR_RIGHT);

    } else if (strncmp(text, "action:", 7) == 0) {
      char* action = text + 7;
      if (strcmp(action, "start") == 0)        startGame();
      else if (strcmp(action, "pause") == 0)   pauseGame();
      else if (strcmp(action, "restart") == 0) { resetGame(); startGame(); }

    } else if (strcmp(text, "sync") == 0) {
      // Cliente solicitou re-sincronização explícita
      broadcastFullStateTo(num);
    }
  }
}

// ============================================================================
// HANDLER HTTP
// ============================================================================
void handleRoot() {
  server.send_P(200, "text/html", HTML_PAGE);
}

void handleBg() {
  server.send_P(200, "text/plain", BACKGROUND_BASE64);
}

// ============================================================================
// SETUP DA PLACA (ARDUINO / ESP32-C3)
// ============================================================================
void setup() {
  Serial.begin(115200);
  // Aguarda inicialização da Serial CDC Nativa do ESP32-C3 (até 1.5s)
  unsigned long startSerial = millis();
  while (!Serial && millis() - startSerial < 1500) { delay(10); }

  Serial.println("\n--- Iniciando Snake para ESP32-C3 (Protocolo de Deltas) ---");

  // Configuração dos Pinos dos Botões
  pinMode(BUTTON_UP_PIN, INPUT_PULLUP);
  pinMode(BUTTON_DOWN_PIN, INPUT_PULLUP);
  pinMode(BUTTON_LEFT_PIN, INPUT_PULLUP);
  pinMode(BUTTON_RIGHT_PIN, INPUT_PULLUP);

  // Inicialização do LED (Pino 8)
  pinMode(PINO_LED, OUTPUT);
  ledReady();

  randomSeed(static_cast<uint32_t>(esp_random()));
  resetGame();

  connectToWiFiOrStartAP();

  // Desativa a economia de energia do Wi-Fi para evitar picos de latência (travadinhas)
  WiFi.setSleep(false);

  // Configuração das rotas HTTP
  server.on("/", handleRoot);
  server.on("/bg", handleBg);
  server.begin();

  // Configuração do WebSocket
  webSocket.begin();
  webSocket.onEvent(webSocketEvent);

  Serial.println("Servidor HTTP e WebSocket iniciados.");
  printAccessLinks();
}

// ============================================================================
// LOOP PRINCIPAL (ARDUINO / ESP32-C3)
// ============================================================================
void loop() {
  server.handleClient();
  webSocket.loop();
  readPhysicalButtons();
  updateGame();
  updateLed();

  // Usar delay(2) em vez de yield() é CRÍTICO no ESP32-C3 (single-core).
  // yield() cede CPU apenas para tarefas de mesma prioridade, bloqueando a
  // tarefa IDLE (prioridade 0). A tarefa IDLE é responsável por limpar a
  // memória de sockets e recursos do WiFi. Sem o delay, ocorre vazamento
  // de memória interno (OOM) e o ESP32 dá crash (RTC_SW_SYS_RST).
  delay(5);

  // Log periódico de heap livre — útil para detectar vazamentos de memória.
  // Se o valor cair continuamente, há um vazamento. Aparece a cada 30s no Serial.
  static unsigned long lastHeapLogMs = 0;
  unsigned long now = millis();
  if (now - lastHeapLogMs >= 30000) {
    lastHeapLogMs = now;
    Serial.printf("[HEAP] Livre: %u bytes | Mínimo histórico: %u bytes\n",
                  ESP.getFreeHeap(), ESP.getMinFreeHeap());
  }
}
