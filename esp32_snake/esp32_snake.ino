#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Adafruit_NeoPixel.h>

// =========================
// CONFIGURACAO DO WIFI
// =========================
// Coloque aqui o Wi-Fi real que o ESP32-C3 deve acessar.
// Importante: ESP32 usa Wi-Fi 2.4 GHz, nao 5 GHz.
const char* WIFI_SSID = "NOME_DO_SEU_WIFI";
const char* WIFI_PASSWORD = "SENHA_DO_SEU_WIFI";

// Caso o ESP32 nao consiga conectar ao Wi-Fi acima,
// ele cria uma rede propria para voce abrir o jogo.
const char* AP_SSID = "Snake_ESP32_C3";
const char* AP_PASSWORD = "12345678";

WebServer server(80);

// =========================
// SERIAL
// =========================
#define DEBUG_SERIAL Serial

// =========================
// PINOS
// =========================
// LED BuiltIn da placa ESP32-C3 Super Mini usado como NeoPixel.
// Algumas placas usam GPIO8. Se a sua for diferente, altere aqui.
#define PINO_LED_BUILTIN      8
#define NUMERO_LEDS_BUILTIN   1

// Botoes fisicos opcionais. O jogo tambem funciona so pelo navegador.
// Use botoes ligando o GPIO ao GND, com INPUT_PULLUP.
const int BUTTON_UP_PIN = 2;
const int BUTTON_DOWN_PIN = 3;
const int BUTTON_LEFT_PIN = 4;
const int BUTTON_RIGHT_PIN = 5;

Adafruit_NeoPixel led(NUMERO_LEDS_BUILTIN, PINO_LED_BUILTIN, NEO_GRB + NEO_KHZ800);

// =========================
// CONFIGURACAO DO JOGO
// =========================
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
bool gamePaused = false;
bool gameOver = false;
bool usingSoftAP = false;

unsigned long lastStepMs = 0;
unsigned long lastButtonReadMs = 0;
unsigned long lastLinkPrintMs = 0;

// =========================
// LED BUILTIN NEOPIXEL
// =========================
void setBuiltinLed(uint8_t red, uint8_t green, uint8_t blue) {
  led.setPixelColor(0, led.Color(red, green, blue));
  led.show();
}

void ledReady() {
  setBuiltinLed(0, 60, 255);
}

void ledPlaying() {
  setBuiltinLed(0, 180, 70);
}

void ledPaused() {
  setBuiltinLed(255, 160, 0);
}

void ledGameOver() {
  setBuiltinLed(255, 0, 0);
}

// =========================
// FUNCOES DO JOGO
// =========================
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
    if (snake[i].x == x && snake[i].y == y) {
      return true;
    }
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
  snake[0] = {static_cast<int8_t>(center), static_cast<int8_t>(center)};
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
}

void startGame() {
  if (gameOver) {
    resetGame();
  }

  gameRunning = true;
  gamePaused = false;
  ledPlaying();
}

void pauseGame() {
  if (!gameRunning || gameOver) {
    return;
  }

  gamePaused = !gamePaused;
  if (gamePaused) {
    ledPaused();
  } else {
    ledPlaying();
    lastStepMs = millis();
  }
}

void setDirection(Direction next) {
  if (gameOver || isOpposite(direction, next)) {
    return;
  }

  pendingDirection = next;

  if (!gameRunning) {
    startGame();
  }
}

unsigned long currentStepMs() {
  unsigned long speedUp = static_cast<unsigned long>(score) * 4;
  if (BASE_STEP_MS <= MIN_STEP_MS + speedUp) {
    return MIN_STEP_MS;
  }
  return BASE_STEP_MS - speedUp;
}

void finishGame() {
  gameRunning = false;
  gamePaused = false;
  gameOver = true;

  if (score > bestScore) {
    bestScore = score;
  }

  ledGameOver();
}

bool hitSelf(Point next, bool ateFood) {
  int limit = ateFood ? snakeLength : snakeLength - 1;

  for (int i = 0; i < limit; i++) {
    if (samePoint(snake[i], next)) {
      return true;
    }
  }

  return false;
}

void updateGame() {
  if (!gameRunning || gamePaused || gameOver) {
    return;
  }

  unsigned long now = millis();
  if (now - lastStepMs < currentStepMs()) {
    return;
  }
  lastStepMs = now;

  direction = pendingDirection;

  Point next = snake[0];
  if (direction == DIR_UP) {
    next.y--;
  } else if (direction == DIR_DOWN) {
    next.y++;
  } else if (direction == DIR_LEFT) {
    next.x--;
  } else {
    next.x++;
  }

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
  }
}

// =========================
// BOTOES FISICOS OPCIONAIS
// =========================
void readPhysicalButtons() {
  unsigned long now = millis();
  if (now - lastButtonReadMs < BUTTON_DEBOUNCE_MS) {
    return;
  }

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

// =========================
// WIFI
// =========================
void startSoftAP() {
  WiFi.mode(WIFI_AP);

  if (strlen(AP_PASSWORD) == 0) {
    WiFi.softAP(AP_SSID);
  } else {
    WiFi.softAP(AP_SSID, AP_PASSWORD);
  }

  usingSoftAP = true;

  DEBUG_SERIAL.println();
  DEBUG_SERIAL.println("Nao foi possivel conectar ao Wi-Fi configurado.");
  DEBUG_SERIAL.println("Modo Access Point iniciado.");
  DEBUG_SERIAL.print("SSID: ");
  DEBUG_SERIAL.println(AP_SSID);
  DEBUG_SERIAL.print("Senha: ");
  DEBUG_SERIAL.println(AP_PASSWORD);
  DEBUG_SERIAL.print("IP do AP: ");
  DEBUG_SERIAL.println(WiFi.softAPIP());
}

void connectToWiFiOrStartAP() {
  usingSoftAP = false;

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  DEBUG_SERIAL.print("Conectando ao Wi-Fi: ");
  DEBUG_SERIAL.println(WIFI_SSID);

  unsigned long startAttemptTime = millis();
  const unsigned long WIFI_TIMEOUT_MS = 20000;

  while (WiFi.status() != WL_CONNECTED &&
         millis() - startAttemptTime < WIFI_TIMEOUT_MS) {
    delay(500);
    DEBUG_SERIAL.print(".");
    DEBUG_SERIAL.flush();
  }

  if (WiFi.status() == WL_CONNECTED) {
    DEBUG_SERIAL.println();
    DEBUG_SERIAL.println("Wi-Fi conectado com sucesso.");
    DEBUG_SERIAL.print("IP: ");
    DEBUG_SERIAL.println(WiFi.localIP());
  } else {
    startSoftAP();
  }
}

void printAccessLinks() {
  DEBUG_SERIAL.println();
  DEBUG_SERIAL.println("===== SNAKE ESP32 =====");

  if (usingSoftAP) {
    DEBUG_SERIAL.print("Rede criada pelo ESP32: ");
    DEBUG_SERIAL.println(AP_SSID);
    DEBUG_SERIAL.print("Senha: ");
    DEBUG_SERIAL.println(AP_PASSWORD);
    DEBUG_SERIAL.print("Acesse: http://");
    DEBUG_SERIAL.println(WiFi.softAPIP());
  } else {
    DEBUG_SERIAL.print("Wi-Fi conectado: ");
    DEBUG_SERIAL.println(WiFi.SSID());
    DEBUG_SERIAL.print("Acesse: http://");
    DEBUG_SERIAL.println(WiFi.localIP());
  }

  DEBUG_SERIAL.println("=======================");
  DEBUG_SERIAL.println();
  DEBUG_SERIAL.flush();
}

// =========================
// PAGINA WEB
// =========================
const char HTML_PAGE[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="pt-BR">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Snake ESP32</title>
  <style>
    :root {
      color-scheme: dark;
      --bg: #101417;
      --panel: #182024;
      --panel2: #202a2f;
      --line: #354249;
      --text: #edf6f0;
      --muted: #9fb1aa;
      --food: #ff6b6b;
      --snake: #60d394;
      --gold: #ffd166;
      --focus: #73d2de;
    }
    * { box-sizing: border-box; }
    body {
      margin: 0;
      min-height: 100vh;
      background: linear-gradient(135deg, #0f1417 0%, #151f22 48%, #17181d 100%);
      color: var(--text);
      font-family: Arial, sans-serif;
      display: flex;
      justify-content: center;
      padding: 18px;
    }
    main {
      width: min(900px, 100%);
      display: grid;
      gap: 14px;
    }
    header {
      display: flex;
      justify-content: space-between;
      align-items: end;
      gap: 12px;
      flex-wrap: wrap;
    }
    h1 {
      font-size: clamp(2.2rem, 12vw, 5rem);
      line-height: 0.9;
      margin: 0 0 8px;
    }
    p { color: var(--muted); margin: 0; }
    .stats { display: flex; gap: 8px; flex-wrap: wrap; }
    .stats span {
      border: 1px solid var(--line);
      border-radius: 8px;
      background: var(--panel);
      padding: 10px 12px;
      min-width: 104px;
      text-align: center;
    }
    .stats strong { color: var(--gold); font-size: 1.3rem; display: block; }
    .board {
      width: min(100%, 72vh);
      aspect-ratio: 1;
      border: 1px solid var(--line);
      border-radius: 8px;
      background: var(--panel);
      justify-self: center;
      overflow: hidden;
      position: relative;
    }
    canvas {
      width: 100%;
      height: 100%;
      display: block;
      touch-action: none;
    }
    .overlay {
      position: absolute;
      inset: 0;
      display: flex;
      align-items: center;
      justify-content: center;
      flex-direction: column;
      text-align: center;
      background: rgba(13, 18, 20, 0.72);
      pointer-events: none;
      padding: 18px;
    }
    .overlay.hidden { display: none; }
    .overlay strong { font-size: clamp(1.8rem, 9vw, 4rem); }
    .overlay span { color: var(--muted); margin-top: 8px; }
    .controls {
      display: grid;
      gap: 10px;
      grid-template-columns: repeat(3, 1fr);
    }
    button {
      min-height: 46px;
      border: 1px solid var(--line);
      border-radius: 8px;
      background: var(--panel2);
      color: var(--text);
      font-weight: bold;
      font-size: 1rem;
    }
    button:active { transform: translateY(1px); }
    .pad {
      display: grid;
      gap: 8px;
      grid-template-areas:
        ". up ."
        "left . right"
        ". down .";
      grid-template-columns: repeat(3, 64px);
      justify-content: center;
    }
    .pad button { width: 64px; aspect-ratio: 1; font-size: 1.35rem; }
    [data-dir="up"] { grid-area: up; }
    [data-dir="down"] { grid-area: down; }
    [data-dir="left"] { grid-area: left; }
    [data-dir="right"] { grid-area: right; }
    @media (max-width: 520px) {
      body { padding: 12px; }
      .controls { grid-template-columns: 1fr; }
      .stats { width: 100%; }
      .stats span { flex: 1; }
    }
  </style>
</head>
<body>
  <main>
    <header>
      <div>
        <h1>Snake</h1>
        <p id="status">Conectando ao ESP32...</p>
      </div>
      <div class="stats">
        <span>Pontos <strong id="score">0</strong></span>
        <span>Recorde <strong id="best">0</strong></span>
      </div>
    </header>

    <div class="board">
      <canvas id="game" width="600" height="600"></canvas>
      <div class="overlay" id="overlay">
        <strong id="overlayTitle">Pronto?</strong>
        <span id="overlayText">Use as setas, WASD ou os botoes.</span>
      </div>
    </div>

    <div class="controls">
      <button onclick="sendControl('start')">Iniciar</button>
      <button onclick="sendControl('pause')">Pausar</button>
      <button onclick="sendControl('restart')">Reiniciar</button>
    </div>

    <div class="pad">
      <button data-dir="up" onclick="sendDirection('up')">&uarr;</button>
      <button data-dir="left" onclick="sendDirection('left')">&larr;</button>
      <button data-dir="right" onclick="sendDirection('right')">&rarr;</button>
      <button data-dir="down" onclick="sendDirection('down')">&darr;</button>
    </div>
  </main>

  <script>
    const canvas = document.getElementById('game');
    const ctx = canvas.getContext('2d');
    const scoreEl = document.getElementById('score');
    const bestEl = document.getElementById('best');
    const statusEl = document.getElementById('status');
    const overlay = document.getElementById('overlay');
    const overlayTitle = document.getElementById('overlayTitle');
    const overlayText = document.getElementById('overlayText');
    const boardSize = 24;
    let lastState = null;
    let touchStart = null;

    function resizeCanvas() {
      const rect = canvas.getBoundingClientRect();
      const dpr = window.devicePixelRatio || 1;
      const rawSize = Math.round(Math.min(rect.width, rect.height) * dpr);
      const size = Math.max(boardSize * 10, Math.floor(rawSize / boardSize) * boardSize);
      if (canvas.width !== size || canvas.height !== size) {
        canvas.width = size;
        canvas.height = size;
        if (lastState) draw(lastState);
      }
    }

    async function sendDirection(dir) {
      await fetch('/input?dir=' + encodeURIComponent(dir)).catch(() => {});
      await update();
    }

    async function sendControl(action) {
      await fetch('/control?action=' + encodeURIComponent(action)).catch(() => {});
      await update();
    }

    async function update() {
      try {
        const response = await fetch('/state');
        const state = await response.json();
        lastState = state;
        draw(state);
        updateHud(state);
      } catch (error) {
        statusEl.textContent = 'Sem resposta do ESP32.';
      }
    }

    function updateHud(state) {
      scoreEl.textContent = state.score;
      bestEl.textContent = state.best;
      if (state.gameOver) {
        statusEl.textContent = 'Fim de jogo.';
        overlayTitle.textContent = 'Fim de jogo';
        overlayText.textContent = 'Toque em reiniciar para jogar de novo.';
        overlay.classList.remove('hidden');
      } else if (state.paused) {
        statusEl.textContent = 'Jogo pausado.';
        overlayTitle.textContent = 'Pausado';
        overlayText.textContent = 'Toque em pausar para continuar.';
        overlay.classList.remove('hidden');
      } else if (!state.running) {
        statusEl.textContent = 'Pronto para jogar.';
        overlayTitle.textContent = 'Pronto?';
        overlayText.textContent = 'Use as setas, WASD ou os botoes.';
        overlay.classList.remove('hidden');
      } else {
        statusEl.textContent = 'Jogo em andamento.';
        overlay.classList.add('hidden');
      }
    }

    function draw(state) {
      resizeCanvas();
      const tile = canvas.width / boardSize;
      ctx.fillStyle = '#151d20';
      ctx.fillRect(0, 0, canvas.width, canvas.height);
      ctx.strokeStyle = 'rgba(255,255,255,0.045)';
      ctx.lineWidth = Math.max(1, window.devicePixelRatio || 1);
      for (let i = 0; i <= boardSize; i++) {
        const p = i * tile + 0.5;
        ctx.beginPath();
        ctx.moveTo(p, 0);
        ctx.lineTo(p, canvas.height);
        ctx.stroke();
        ctx.beginPath();
        ctx.moveTo(0, p);
        ctx.lineTo(canvas.width, p);
        ctx.stroke();
      }

      ctx.fillStyle = '#ff6b6b';
      ctx.beginPath();
      ctx.arc((state.food.x + 0.5) * tile, (state.food.y + 0.5) * tile, tile * 0.34, 0, Math.PI * 2);
      ctx.fill();

      state.snake.forEach((part, index) => {
        const inset = index === 0 ? tile * 0.08 : tile * 0.12;
        ctx.fillStyle = index === 0 ? '#60d394' : '#3dbb74';
        roundRect(part.x * tile + inset, part.y * tile + inset, tile - inset * 2, tile - inset * 2, tile * 0.25);
        ctx.fill();
      });
    }

    function roundRect(x, y, w, h, r) {
      ctx.beginPath();
      ctx.moveTo(x + r, y);
      ctx.arcTo(x + w, y, x + w, y + h, r);
      ctx.arcTo(x + w, y + h, x, y + h, r);
      ctx.arcTo(x, y + h, x, y, r);
      ctx.arcTo(x, y, x + w, y, r);
      ctx.closePath();
    }

    document.addEventListener('keydown', (event) => {
      const keys = {
        ArrowUp: 'up', w: 'up', W: 'up',
        ArrowDown: 'down', s: 'down', S: 'down',
        ArrowLeft: 'left', a: 'left', A: 'left',
        ArrowRight: 'right', d: 'right', D: 'right'
      };
      if (keys[event.key]) {
        event.preventDefault();
        sendDirection(keys[event.key]);
      } else if (event.key === ' ' || event.key === 'Enter') {
        event.preventDefault();
        sendControl('start');
      } else if (event.key === 'p' || event.key === 'P') {
        sendControl('pause');
      } else if (event.key === 'r' || event.key === 'R') {
        sendControl('restart');
      }
    });

    canvas.addEventListener('touchstart', (event) => {
      const touch = event.changedTouches[0];
      touchStart = { x: touch.clientX, y: touch.clientY };
    }, { passive: true });

    canvas.addEventListener('touchend', (event) => {
      if (!touchStart) return;
      const touch = event.changedTouches[0];
      const dx = touch.clientX - touchStart.x;
      const dy = touch.clientY - touchStart.y;
      touchStart = null;
      if (Math.max(Math.abs(dx), Math.abs(dy)) < 24) return;
      sendDirection(Math.abs(dx) > Math.abs(dy) ? (dx > 0 ? 'right' : 'left') : (dy > 0 ? 'down' : 'up'));
    }, { passive: true });

    window.addEventListener('resize', resizeCanvas);
    setInterval(update, 120);
    resizeCanvas();
    update();
  </script>
</body>
</html>
)rawliteral";

// =========================
// ROTAS DO WEBSERVER
// =========================
void handleRoot() {
  server.send_P(200, "text/html", HTML_PAGE);
}

String directionToString(Direction dir) {
  if (dir == DIR_UP) {
    return "up";
  }
  if (dir == DIR_DOWN) {
    return "down";
  }
  if (dir == DIR_LEFT) {
    return "left";
  }
  return "right";
}

void handleState() {
  String json = "{";
  json += "\"boardSize\":" + String(BOARD_SIZE) + ",";
  json += "\"score\":" + String(score) + ",";
  json += "\"best\":" + String(bestScore) + ",";
  json += "\"running\":" + String(gameRunning ? "true" : "false") + ",";
  json += "\"paused\":" + String(gamePaused ? "true" : "false") + ",";
  json += "\"gameOver\":" + String(gameOver ? "true" : "false") + ",";
  json += "\"direction\":\"" + directionToString(direction) + "\",";
  json += "\"food\":{\"x\":" + String(food.x) + ",\"y\":" + String(food.y) + "},";
  json += "\"snake\":[";

  for (int i = 0; i < snakeLength; i++) {
    if (i > 0) {
      json += ",";
    }
    json += "{\"x\":" + String(snake[i].x) + ",\"y\":" + String(snake[i].y) + "}";
  }

  json += "]}";
  server.send(200, "application/json", json);
}

void handleInput() {
  String dir = server.arg("dir");

  if (dir == "up") {
    setDirection(DIR_UP);
  } else if (dir == "down") {
    setDirection(DIR_DOWN);
  } else if (dir == "left") {
    setDirection(DIR_LEFT);
  } else if (dir == "right") {
    setDirection(DIR_RIGHT);
  }

  server.send(200, "text/plain", "ok");
}

void handleControl() {
  String action = server.arg("action");

  if (action == "start") {
    startGame();
  } else if (action == "pause") {
    pauseGame();
  } else if (action == "restart") {
    resetGame();
    startGame();
  }

  server.send(200, "text/plain", "ok");
}

// =========================
// SETUP
// =========================
void setup() {
  DEBUG_SERIAL.begin(115200);
  delay(1000);

  DEBUG_SERIAL.println();
  DEBUG_SERIAL.println("--- Iniciando Snake para ESP32-C3 ---");
  DEBUG_SERIAL.flush();

  pinMode(BUTTON_UP_PIN, INPUT_PULLUP);
  pinMode(BUTTON_DOWN_PIN, INPUT_PULLUP);
  pinMode(BUTTON_LEFT_PIN, INPUT_PULLUP);
  pinMode(BUTTON_RIGHT_PIN, INPUT_PULLUP);

  led.begin();
  led.setBrightness(50);
  ledReady();

  randomSeed(static_cast<uint32_t>(esp_random()));
  resetGame();

  connectToWiFiOrStartAP();

  server.on("/", handleRoot);
  server.on("/state", handleState);
  server.on("/input", handleInput);
  server.on("/control", handleControl);
  server.begin();

  DEBUG_SERIAL.println("Servidor HTTP iniciado.");
  printAccessLinks();
}

// =========================
// LOOP PRINCIPAL
// =========================
void loop() {
  server.handleClient();
  readPhysicalButtons();
  updateGame();

  unsigned long now = millis();
  if (now - lastLinkPrintMs >= 10000) {
    lastLinkPrintMs = now;
    printAccessLinks();
  }
}
