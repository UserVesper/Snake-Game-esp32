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
const unsigned long BASE_STEP_MS = 160;
const unsigned long MIN_STEP_MS = 70;
const unsigned long BUTTON_DEBOUNCE_MS = 140;

struct Point {
  int8_t x;
  int8_t y;
};

enum Direction {
  DIR_UP,
  DIR_DOWN,
  DIR_LEFT,
  DIR_RIGHT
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
void broadcastGameState();

bool samePoint(Point a, Point b) {
  return a.x == b.x && a.y == b.y;
}

bool isOpposite(Direction current, Direction next) {
  return (current == DIR_UP && next == DIR_DOWN) ||
         (current == DIR_DOWN && next == DIR_UP) ||
         (current == DIR_LEFT && next == DIR_RIGHT) ||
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
  broadcastGameState();
}

void startGame() {
  if (gameOver) resetGame();
  gameRunning = true;
  gamePaused = false;
  ledPlaying();
  broadcastGameState();
}

void pauseGame() {
  if (!gameRunning || gameOver) return;
  gamePaused = !gamePaused;
  if (gamePaused) {
    ledPaused();
  } else {
    ledPlaying();
    lastStepMs = millis();
  }
  broadcastGameState();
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
  broadcastGameState();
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

  if (ateFood) spawnFood();
  broadcastGameState();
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
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 Snake Game</title>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      background: #0f172a; color: #f8fafc; font-family: system-ui, sans-serif;
      min-height: 100vh; display: flex; align-items: center; justify-content: center; p: 16px;
    }
    .app { width: 100%; max-width: 500px; display: flex; flex-direction: column; gap: 16px; }
    .header { display: flex; justify-content: space-between; align-items: center; }
    .title h1 { font-size: 1.5rem; color: #38bdf8; }
    .stats { display: flex; gap: 12px; font-size: 0.9rem; }
    .stats div { background: #1e293b; padding: 6px 12px; border-radius: 8px; border: 1px solid #334155; }
    .board-container { position: relative; width: 100%; aspect-ratio: 1; background: #020617; border-radius: 12px; border: 2px solid #334155; overflow: hidden; }
    canvas { width: 100%; height: 100%; display: block; }
    .overlay {
      position: absolute; inset: 0; background: rgba(15, 23, 42, 0.85); backdrop-filter: blur(4px);
      display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 8px; text-align: center; p: 16px;
    }
    .overlay.hidden { display: none; }
    .btn-group { display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px; }
    button {
      background: #1e293b; color: #f8fafc; border: 1px solid #334155; padding: 12px; border-radius: 8px;
      font-weight: 600; cursor: pointer; user-select: none; touch-action: manipulation;
    }
    button:active { background: #334155; transform: scale(0.98); }
    .btn-primary { background: #0284c7; border-color: #0369a1; }
    .dpad {
      display: grid;
      grid-template-columns: repeat(3, 1fr);
      grid-template-rows: repeat(3, 1fr);
      gap: 6px;
      width: 210px;
      height: 210px;
      margin: 12px auto 0;
      padding: 10px;
      background: #090d16;
      border: 2px solid #334155;
      border-radius: 50%;
      box-shadow: inset 0 2px 8px rgba(0, 0, 0, 0.6), 0 6px 20px rgba(0, 0, 0, 0.4);
      user-select: none;
      -webkit-user-select: none;
      touch-action: manipulation;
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
      box-shadow: 0 4px 6px rgba(0, 0, 0, 0.25);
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
      grid-column: 2;
      grid-row: 1;
      border-radius: 14px 14px 4px 4px;
    }
    .dpad .left {
      grid-column: 1;
      grid-row: 2;
      border-radius: 14px 4px 4px 14px;
    }
    .dpad .right {
      grid-column: 3;
      grid-row: 2;
      border-radius: 4px 14px 14px 4px;
    }
    .dpad .down {
      grid-column: 2;
      grid-row: 3;
      border-radius: 4px 4px 12px 12px;
    }
    .dpad-center {
      grid-column: 2;
      grid-row: 2;
      display: flex;
      align-items: center;
      justify-content: center;
      background: #0f172a;
      border: 1px solid #1e293b;
      border-radius: 8px;
    }
    .dpad-pivot {
      width: 14px;
      height: 14px;
      background: radial-gradient(circle, #38bdf8 0%, #0f172a 75%);
      border-radius: 50%;
      opacity: 0.7;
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
    <div class="board-container">
      <canvas id="canvas" width="480" height="480"></canvas>
      <div id="overlay" class="overlay">
        <h2 id="ovTitle">Snake Game</h2>
        <p id="ovSub">Pressione Iniciar para jogar</p>
      </div>
    </div>
    <div class="btn-group">
      <button class="btn-primary" onclick="sendControl('start')">Iniciar</button>
      <button onclick="sendControl('pause')">Pausar</button>
      <button onclick="sendControl('restart')">Reiniciar</button>
    </div>
    <div class="dpad" aria-label="Controles direcionais">
      <button class="dbtn up" id="btnUp" aria-label="Cima">
        <svg viewBox="0 0 24 24" width="26" height="26" fill="currentColor"><path d="M12 4l-9 11h18z"/></svg>
      </button>
      <button class="dbtn left" id="btnLeft" aria-label="Esquerda">
        <svg viewBox="0 0 24 24" width="26" height="26" fill="currentColor"><path d="M4 12l11-9v18z"/></svg>
      </button>
      <div class="dpad-center"><div class="dpad-pivot"></div></div>
      <button class="dbtn right" id="btnRight" aria-label="Direita">
        <svg viewBox="0 0 24 24" width="26" height="26" fill="currentColor"><path d="M20 12l-11 9V3z"/></svg>
      </button>
      <button class="dbtn down" id="btnDown" aria-label="Baixo">
        <svg viewBox="0 0 24 24" width="26" height="26" fill="currentColor"><path d="M12 20l9-11H3z"/></svg>
      </button>
    </div>
  </div>

  <script>
    const canvas  = document.getElementById('canvas');
    const ctx     = canvas.getContext('2d');
    const BOARD   = 24;
    const CS      = canvas.width / BOARD;
    const wsDot   = document.getElementById('wsDot');
    const wsLabel = document.getElementById('wsLabel');

    let foodPhase = 0;
    let ws;
    let lastState = null;

    function initWebSocket() {
      ws = new WebSocket('ws://' + location.hostname + ':81/');
      ws.onopen    = () => { wsDot.classList.add('connected'); wsLabel.textContent = 'CONECTADO'; };
      ws.onclose   = () => { wsDot.classList.remove('connected'); wsLabel.textContent = 'RECONECTANDO...'; setTimeout(initWebSocket, 2000); };
      ws.onmessage = (event) => { lastState = JSON.parse(event.data); renderState(lastState); };
    }

    function sendDir(dir)   { if(ws && ws.readyState === WebSocket.OPEN) ws.send('dir:' + dir); }
    function sendControl(a) { if(ws && ws.readyState === WebSocket.OPEN) ws.send('action:' + a); }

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
      if (e.code === 'Space') { e.preventDefault(); sendControl('start'); }
      if (e.code === 'KeyP')  sendControl('pause');
      if (e.code === 'KeyR')  sendControl('restart');
    });

    function renderState(data) {
      document.getElementById('score').textContent = data.score;
      document.getElementById('best').textContent  = data.bestScore;
      const overlay   = document.getElementById('overlay');
      const isDesktop = window.matchMedia('(hover: hover) and (pointer: fine)').matches;
      if (data.gameOver) {
        overlay.classList.remove('hidden');
        document.getElementById('ovTitle').textContent = 'GAME OVER';
        document.getElementById('ovSub').textContent   = 'Pontuacao final: ' + data.score;
      } else if (data.gamePaused) {
        overlay.classList.remove('hidden');
        document.getElementById('ovTitle').textContent = 'PAUSADO';
        document.getElementById('ovSub').textContent   = isDesktop ? 'Pressione P ou clique em Pausar para continuar' : 'Toque em Pausar para continuar';
      } else if (!data.gameRunning) {
        overlay.classList.remove('hidden');
        document.getElementById('ovTitle').textContent = 'SNAKE';
        document.getElementById('ovSub').textContent   = isDesktop ? 'Setas/WASD: Mover | Espaco: Iniciar | P: Pausar | R: Reiniciar' : 'Use as setas na tela e os botoes abaixo para jogar';
      } else {
        overlay.classList.add('hidden');
      }
      drawBoard(data);
    }

    function drawBoard(data) {
      ctx.clearRect(0, 0, canvas.width, canvas.height);

      // Fundo semi-transparente para preservar a imagem de fundo
      ctx.fillStyle = 'rgba(2, 9, 23, 0.72)';
      ctx.fillRect(0, 0, canvas.width, canvas.height);

      // ── GRADE DETALHADA ──────────────────────────────────────────────────────
      // Linhas de grade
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

      // ── COMIDA — brilho pulsante neon ────────────────────────────────────────
      foodPhase = (foodPhase + 0.07) % (Math.PI * 2);
      const pulse = Math.sin(foodPhase);
      const fx = (data.food.x + 0.5) * CS;
      const fy = (data.food.y + 0.5) * CS;
      const fr = CS * 0.35 + pulse * 1.2;
      ctx.save();
      // Aura externa
      ctx.shadowColor = '#ff2d55'; ctx.shadowBlur = 18 + 8*pulse;
      // Corpo da comida
      ctx.fillStyle = `hsl(${345 + 10*pulse}, 100%, 60%)`;
      ctx.beginPath(); ctx.arc(fx, fy, fr, 0, Math.PI*2); ctx.fill();
      // Destaque brilhante
      ctx.shadowBlur = 0;
      ctx.fillStyle = 'rgba(255,200,200,0.5)';
      ctx.beginPath(); ctx.arc(fx - fr*0.3, fy - fr*0.3, fr*0.3, 0, Math.PI*2); ctx.fill();
      // Miolo branco
      ctx.fillStyle = 'rgba(255,255,255,0.25)';
      ctx.beginPath(); ctx.arc(fx - fr*0.15, fy - fr*0.15, fr*0.18, 0, Math.PI*2); ctx.fill();
      ctx.restore();

      // ── COBRA ────────────────────────────────────────────────────────────────
      if (data.snake.length === 0) { return; }

      // Inferir direção da cabeça comparando os dois primeiros segmentos
      const head = data.snake[0];
      const neck = data.snake.length > 1 ? data.snake[1] : { x: head.x - 1, y: head.y };
      const dx = head.x - neck.x;
      const dy = head.y - neck.y;
      const angle = Math.atan2(dy, dx); // radians: direção de movimento

      // CORPO — do rabo até o pescoço (ordem reversa para cabeça ficar por cima)
      for (let i = data.snake.length - 1; i >= 1; i--) {
        const pt  = data.snake[i];
        const px  = pt.x * CS + 1;
        const py  = pt.y * CS + 1;
        const w   = CS - 2;
        const t   = 1 - i / data.snake.length;          // 0 (rabo) → 1 (pescoço)
        const rad = w * (0.25 + 0.12 * t);               // mais redondo perto da cabeça

        ctx.save();
        ctx.shadowColor = 'rgba(56,189,248,0.45)';
        ctx.shadowBlur  = 4 + 5 * t;

        // Gradiente por segmento: pescoço mais claro, rabo mais escuro
        const g = ctx.createLinearGradient(px, py, px + w, py + w);
        g.addColorStop(0, `rgba(${7 + 30*t}, ${80 + 80*t}, ${180 + 20*t}, 0.95)`);
        g.addColorStop(1, `rgba(${2 + 10*t}, ${50 + 60*t}, ${140 + 20*t}, 0.8)`);
        ctx.fillStyle = g;

        ctx.beginPath();
        if (ctx.roundRect) { ctx.roundRect(px, py, w, w, rad); } else { ctx.rect(px, py, w, w); }
        ctx.fill();

        // Escama: linha de divisão sutil no centro do segmento
        ctx.strokeStyle = `rgba(56,189,248,${0.06 + 0.08*t})`;
        ctx.lineWidth = 0.6;
        ctx.beginPath(); ctx.moveTo(px + w*0.5, py + w*0.15); ctx.lineTo(px + w*0.5, py + w*0.85); ctx.stroke();
        ctx.beginPath(); ctx.moveTo(px + w*0.15, py + w*0.5); ctx.lineTo(px + w*0.85, py + w*0.5); ctx.stroke();

        ctx.restore();
      }

      // CABEÇA — forma orientada + olhos + língua
      const hx  = head.x * CS;
      const hy  = head.y * CS;
      const hw  = CS;

      ctx.save();
      ctx.translate(hx + hw/2, hy + hw/2);
      ctx.rotate(angle);

      // Corpo da cabeça — retângulo levemente trapezoidal (mais largo na frente)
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

      // "Focinho" — ponta arredondada levemente mais à frente
      ctx.shadowBlur = 8;
      ctx.fillStyle = '#a5f3fc';
      ctx.beginPath(); ctx.ellipse(hw/2 - hw*0.12, 0, hw*0.18, hw*0.26, 0, 0, Math.PI*2); ctx.fill();

      // Olhos — posicionados na parte frontal da cabeça
      ctx.shadowBlur = 10; ctx.shadowColor = '#fff';
      ctx.fillStyle = '#ffffff';
      [[-1, -0.25], [-1, 0.25]].forEach(([ex, ey]) => {
        const eyeX = hw * ex * 0.12;
        const eyeY = hw * ey;
        ctx.beginPath(); ctx.arc(eyeX, eyeY, hw * 0.13, 0, Math.PI*2); ctx.fill();
        // Pupila
        ctx.fillStyle = '#0a0a1a'; ctx.shadowBlur = 0;
        ctx.beginPath(); ctx.arc(eyeX + hw*0.02, eyeY, hw*0.07, 0, Math.PI*2); ctx.fill();
        // Brilho da pupila
        ctx.fillStyle = 'rgba(255,255,255,0.7)';
        ctx.beginPath(); ctx.arc(eyeX, eyeY - hw*0.04, hw*0.03, 0, Math.PI*2); ctx.fill();
        ctx.fillStyle = '#ffffff'; ctx.shadowColor = '#fff'; ctx.shadowBlur = 10;
      });

      // Língua bifurcada — pisca com foodPhase
      if (Math.sin(foodPhase * 3) > -0.3) {
        ctx.shadowColor = '#e040fb'; ctx.shadowBlur = 8;
        ctx.strokeStyle = '#f0abfc'; ctx.lineWidth = 1.5; ctx.lineCap = 'round';
        const tongueBase = hw/2 - hw*0.04;
        const tongueLen  = hw * 0.28;
        ctx.beginPath(); ctx.moveTo(tongueBase, 0); ctx.lineTo(tongueBase + tongueLen*0.6, 0); ctx.stroke();
        ctx.beginPath(); ctx.moveTo(tongueBase + tongueLen*0.6, 0); ctx.lineTo(tongueBase + tongueLen, -hw*0.12); ctx.stroke();
        ctx.beginPath(); ctx.moveTo(tongueBase + tongueLen*0.6, 0); ctx.lineTo(tongueBase + tongueLen, hw*0.12); ctx.stroke();
      }

      ctx.restore();
    }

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

    initWebSocket();
    bindDpad();
  </script>
</body>
</html>
)rawliteral";

// ============================================================================
// WEBSOCKET E HANDLERS HTTP
// ============================================================================
void handleRoot() {
  server.send_P(200, "text/html", HTML_PAGE);
}

void handleBg() {
  server.send_P(200, "text/plain", BACKGROUND_BASE64);
}

void broadcastGameState() {
  // Otimização: Evitar uso da classe String para poupar memória e CPU.
  // Calcula o tamanho exato necessário: ~150 bytes de cabeçalho + max 16 bytes por parte da cobra
  size_t maxLen = 150 + (snakeLength * 16);
  char* json = (char*) malloc(maxLen);
  
  if (!json) {
    Serial.println("Erro: Memoria insuficiente para gerar o JSON");
    return;
  }

  int len = snprintf(json, maxLen, 
    "{\"score\":%d,\"bestScore\":%d,\"gameRunning\":%s,\"gamePaused\":%s,\"gameOver\":%s,\"food\":{\"x\":%d,\"y\":%d},\"snake\":[",
    score, bestScore, 
    gameRunning ? "true" : "false", 
    gamePaused ? "true" : "false", 
    gameOver ? "true" : "false", 
    food.x, food.y);

  for (int i = 0; i < snakeLength; i++) {
    len += snprintf(json + len, maxLen - len, 
      "%s{\"x\":%d,\"y\":%d}", 
      (i > 0) ? "," : "", snake[i].x, snake[i].y);
  }

  snprintf(json + len, maxLen - len, "]}");
  
  webSocket.broadcastTXT(json);
  free(json);
}

void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  if (type == WStype_TEXT) {
    String text = (char*)payload;
    if (text.startsWith("dir:")) {
      String dir = text.substring(4);
      if (dir == "up") setDirection(DIR_UP);
      else if (dir == "down") setDirection(DIR_DOWN);
      else if (dir == "left") setDirection(DIR_LEFT);
      else if (dir == "right") setDirection(DIR_RIGHT);
    } else if (text.startsWith("action:")) {
      String action = text.substring(7);
      if (action == "start") startGame();
      else if (action == "pause") pauseGame();
      else if (action == "restart") { resetGame(); startGame(); }
    }
  } else if (type == WStype_CONNECTED) {
    // Ao conectar, envia o estado inicial pro cliente
    broadcastGameState();
  }
}

// ============================================================================
// SETUP DA PLACA (ARDUINO / ESP32-C3)
// ============================================================================
void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println("\n--- Iniciando Snake para ESP32-C3 ---");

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
}
