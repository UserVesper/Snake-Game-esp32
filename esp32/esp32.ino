#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>

// ============================================================================
// CONFIGURAÇÃO DO LED (GPIO 8)
// ============================================================================
#define PINO_LED      8   // Pino do LED Built-in do ESP32-C3 Super Mini (ativo em LOW)

// ============================================================================
// CONFIGURAÇÃO DO WI-FI (REDE CRIADA PELO ESP32)
// ============================================================================
// O ESP32 cria sua própria rede Wi-Fi Access Point para conexão direta:
const char* AP_SSID       = "Snake_ESP32_C3";
const char* AP_PASSWORD   = "12345678";

// ============================================================================
// CONFIGURAÇÃO DO PLANO DE FUNDO
// ============================================================================
// Defina como 0 para DESATIVAR a imagem de fundo (compilação super rápida em 2s!)
// Defina como 1 para ATIVAR a imagem de fundo GIF (background.h)
#define ENABLE_BACKGROUND_IMAGE   1

#if ENABLE_BACKGROUND_IMAGE
  #include "background.h"
#else
  const char BACKGROUND_BASE64[] PROGMEM = "";
#endif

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
const unsigned long BASE_STEP_MS = 100;
const unsigned long MIN_STEP_MS = 10;
const unsigned long BUTTON_DEBOUNCE_MS = 100;
unsigned long stepSpeedMs = 100;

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
bool gameWon     = false;
bool usingSoftAP  = false;

unsigned long lastStepMs       = 0;
unsigned long lastButtonReadMs = 0;
unsigned long lastLinkPrintMs  = 0;
unsigned long lastBroadcastMs  = 0;
const unsigned long MIN_BROADCAST_INTERVAL_MS = 25; // Throttle: max ~40 deltas/s
bool pendingFullSync = false; // Flag para re-sync quando deltas são pulados
unsigned long lastPeriodicSyncMs = 0;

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
#define EVT_VICTORY     0x05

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
// BOT IA — A* AVANÇADO COM BFS DE SEGURANÇA, TAIL-FOLLOWING E FLOOD-FILL
// ============================================================================
// Otimizado para ESP32-C3: orçamento de tempo de 30ms por tick, yield() em
// loops pesados, e BFS leve (O(n)) para verificação de segurança em vez de A*.
// ============================================================================
bool aiMode = false;
bool reverseMode = false;

// Orçamento máximo de CPU por tick da IA (em milissegundos)
static const unsigned long AI_TIME_BUDGET_MS = 30;
static unsigned long s_aiStartMs = 0;

struct AStarNode {
  int16_t g;
  int16_t h;
  int8_t parentX;
  int8_t parentY;
  bool inOpen;
  bool inClosed;
};

static AStarNode s_nodes[BOARD_SIZE][BOARD_SIZE];
static Point s_openList[BOARD_SIZE * BOARD_SIZE];
static int s_openCount = 0;

static Point s_vSnakeBuf[MAX_SNAKE_LENGTH];
static Point s_pathBuf[BOARD_SIZE * BOARD_SIZE];
static Point s_dummyPathBuf[BOARD_SIZE * BOARD_SIZE];
static bool s_visited[BOARD_SIZE][BOARD_SIZE];
static Point s_bfsQueue[BOARD_SIZE * BOARD_SIZE];

// Declarações prévias para integração limpa
void setDirection(Direction next);
bool isOpposite(Direction current, Direction next);

// Checa se o orçamento de tempo da IA foi excedido
inline bool aiTimedOut() {
  return (millis() - s_aiStartMs) >= AI_TIME_BUDGET_MS;
}

// ── BFS de Acessibilidade (O(n) — muito mais leve que A*) ───────────────────
// Retorna true se 'target' é alcançável a partir de 'start', dados os obstáculos.
// Não constrói caminho, apenas verifica conectividade. Reutiliza s_visited e s_bfsQueue.
bool canReach(Point start, Point target, const Point* body, int bodyLen, bool treatTailAsWalkable) {
  if (start.x == target.x && start.y == target.y) return true;

  for (int y = 0; y < BOARD_SIZE; y++) {
    for (int x = 0; x < BOARD_SIZE; x++) {
      s_visited[y][x] = false;
    }
  }

  for (int i = 0; i < bodyLen; i++) {
    int sx = body[i].x;
    int sy = body[i].y;
    if (sx >= 0 && sx < BOARD_SIZE && sy >= 0 && sy < BOARD_SIZE) {
      s_visited[sy][sx] = true;
    }
  }

  if (treatTailAsWalkable && bodyLen > 0) {
    int tx = body[bodyLen - 1].x;
    int ty = body[bodyLen - 1].y;
    if (tx >= 0 && tx < BOARD_SIZE && ty >= 0 && ty < BOARD_SIZE) {
      s_visited[ty][tx] = false;
    }
  }

  // Alvo sempre acessível
  if (target.x >= 0 && target.x < BOARD_SIZE && target.y >= 0 && target.y < BOARD_SIZE) {
    s_visited[target.y][target.x] = false;
  }

  // Partida sempre desbloqueada
  s_visited[start.y][start.x] = true;
  s_bfsQueue[0] = start;
  int headIdx = 0;
  int tailIdx = 1;

  const int dx[4] = { 0, 0, -1, 1 };
  const int dy[4] = { -1, 1, 0, 0 };

  while (headIdx < tailIdx) {
    Point curr = s_bfsQueue[headIdx++];

    for (int i = 0; i < 4; i++) {
      int nx = curr.x + dx[i];
      int ny = curr.y + dy[i];

      if (nx < 0 || nx >= BOARD_SIZE || ny < 0 || ny >= BOARD_SIZE) continue;
      if (s_visited[ny][nx]) continue;

      if (nx == target.x && ny == target.y) return true;

      s_visited[ny][nx] = true;
      s_bfsQueue[tailIdx++] = { static_cast<int8_t>(nx), static_cast<int8_t>(ny) };
    }
  }

  return false;
}

// ── A* genérico com yield() para evitar WDT reset ──────────────────────────
bool findPathAStar(Point start, Point target, const Point* body, int bodyLen, bool treatTailAsWalkable, Point* outPath, int &outPathLen) {
  outPathLen = 0;
  if (start.x == target.x && start.y == target.y) return true;

  for (int y = 0; y < BOARD_SIZE; y++) {
    for (int x = 0; x < BOARD_SIZE; x++) {
      s_nodes[y][x].g = 32767;
      s_nodes[y][x].h = 0;
      s_nodes[y][x].parentX = -1;
      s_nodes[y][x].parentY = -1;
      s_nodes[y][x].inOpen = false;
      s_nodes[y][x].inClosed = false;
    }
  }

  for (int i = 0; i < bodyLen; i++) {
    int sx = body[i].x;
    int sy = body[i].y;
    if (sx >= 0 && sx < BOARD_SIZE && sy >= 0 && sy < BOARD_SIZE) {
      s_nodes[sy][sx].inClosed = true;
    }
  }

  if (treatTailAsWalkable && bodyLen > 0) {
    int tx = body[bodyLen - 1].x;
    int ty = body[bodyLen - 1].y;
    if (tx >= 0 && tx < BOARD_SIZE && ty >= 0 && ty < BOARD_SIZE) {
      s_nodes[ty][tx].inClosed = false;
    }
  }

  if (target.x >= 0 && target.x < BOARD_SIZE && target.y >= 0 && target.y < BOARD_SIZE) {
    s_nodes[target.y][target.x].inClosed = false;
  }

  s_nodes[start.y][start.x].g = 0;
  s_nodes[start.y][start.x].h = abs(start.x - target.x) + abs(start.y - target.y);
  s_nodes[start.y][start.x].inClosed = false;
  s_nodes[start.y][start.x].inOpen = true;

  s_openList[0] = start;
  s_openCount = 1;

  bool pathFound = false;
  int iterations = 0;

  while (s_openCount > 0) {
    // Yield a cada 64 iterações para evitar WDT reset
    if ((++iterations & 63) == 0) yield();

    // Aborta se excedeu o orçamento de tempo
    if (aiTimedOut()) return false;

    int bestIdx = 0;
    int bestF = s_nodes[s_openList[0].y][s_openList[0].x].g + s_nodes[s_openList[0].y][s_openList[0].x].h;

    for (int i = 1; i < s_openCount; i++) {
      Point p = s_openList[i];
      int f = s_nodes[p.y][p.x].g + s_nodes[p.y][p.x].h;
      if (f < bestF) {
        bestF = f;
        bestIdx = i;
      }
    }

    Point curr = s_openList[bestIdx];
    s_openList[bestIdx] = s_openList[s_openCount - 1];
    s_openCount--;

    s_nodes[curr.y][curr.x].inOpen = false;
    s_nodes[curr.y][curr.x].inClosed = true;

    if (curr.x == target.x && curr.y == target.y) {
      pathFound = true;
      break;
    }

    const int dx[4] = { 0, 0, -1, 1 };
    const int dy[4] = { -1, 1, 0, 0 };

    for (int i = 0; i < 4; i++) {
      int nx = curr.x + dx[i];
      int ny = curr.y + dy[i];

      if (nx < 0 || nx >= BOARD_SIZE || ny < 0 || ny >= BOARD_SIZE) continue;
      if (s_nodes[ny][nx].inClosed) continue;

      int newG = s_nodes[curr.y][curr.x].g + 1;

      if (!s_nodes[ny][nx].inOpen || newG < s_nodes[ny][nx].g) {
        s_nodes[ny][nx].g = newG;
        s_nodes[ny][nx].h = abs(nx - target.x) + abs(ny - target.y);
        s_nodes[ny][nx].parentX = curr.x;
        s_nodes[ny][nx].parentY = curr.y;

        if (!s_nodes[ny][nx].inOpen) {
          s_nodes[ny][nx].inOpen = true;
          s_openList[s_openCount++] = { static_cast<int8_t>(nx), static_cast<int8_t>(ny) };
        }
      }
    }
  }

  if (!pathFound) return false;

  int tempLen = 0;
  int cx = target.x;
  int cy = target.y;

  while (!(cx == start.x && cy == start.y)) {
    if (tempLen < BOARD_SIZE * BOARD_SIZE) {
      s_dummyPathBuf[tempLen++] = { static_cast<int8_t>(cx), static_cast<int8_t>(cy) };
    }
    int px = s_nodes[cy][cx].parentX;
    int py = s_nodes[cy][cx].parentY;
    if (px == -1 || py == -1) break;
    cx = px;
    cy = py;
  }

  outPathLen = tempLen;
  for (int i = 0; i < tempLen; i++) {
    outPath[i] = s_dummyPathBuf[tempLen - 1 - i];
  }

  return outPathLen > 0;
}

// ── Simulação Virtual + BFS leve de segurança ──────────────────────────────
// Simula a cobra percorrendo o caminho até a comida e verifica se a cauda
// continua alcançável usando BFS O(n) em vez de A* O(n²).
bool isPathSafeToFood(const Point* foodPath, int foodPathLen) {
  // Aborta se já excedemos o orçamento
  if (aiTimedOut()) return false;

  int vLen = snakeLength;
  for (int i = 0; i < vLen; i++) {
    s_vSnakeBuf[i] = snake[i];
  }

  for (int step = 0; step < foodPathLen; step++) {
    Point nextHead = foodPath[step];
    bool eating = (step == foodPathLen - 1);

    if (eating && vLen < MAX_SNAKE_LENGTH) {
      vLen++;
    }
    for (int i = vLen - 1; i > 0; i--) {
      s_vSnakeBuf[i] = s_vSnakeBuf[i - 1];
    }
    s_vSnakeBuf[0] = nextHead;
  }

  // BFS leve: apenas verifica se a cauda é alcançável (sem construir caminho)
  Point vHead = s_vSnakeBuf[0];
  Point vTail = s_vSnakeBuf[vLen - 1];

  return canReach(vHead, vTail, s_vSnakeBuf, vLen, true);
}

// ── Ciclo Hamiltoniano Pré-Computado (Zigzag Serpentina) ────────────────────
// Percorre TODAS as 576 células do tabuleiro 24×24 em uma sequência cíclica:
//   Coluna 0 desce (0,0)→(0,23), depois zigzag colunas 1-23 entre linhas 1-23,
//   fecha o ciclo voltando pela linha 0: (23,0)→(22,0)→...→(1,0)→(0,0).
//
// Vantagens sobre tail-following:
//   • Preenche todo o espaço sistematicamente
//   • Nunca se encurrala (matematicamente seguro)
//   • O(1) por tick (sem busca, apenas lookup)
// ────────────────────────────────────────────────────────────────────────────

// Retorna o índice (0..575) de uma célula no ciclo Hamiltoniano
int getCycleIndex(int x, int y) {
  // Coluna 0: desce de (0,0) a (0,23) → índices 0..23
  if (x == 0) return y;

  // Linha 0 (retorno): (23,0)→(22,0)→...→(1,0) → índices 553..575
  if (y == 0) return 24 + 23 * (BOARD_SIZE - 1) + (BOARD_SIZE - 1 - x);

  // Zigzag colunas 1..23, linhas 1..23
  int col = x - 1;  // 0..22
  int colBase = 24 + col * (BOARD_SIZE - 1);

  if (x % 2 == 1) {
    // Coluna ímpar: sobe (linha 23 primeiro, linha 1 por último)
    return colBase + (BOARD_SIZE - 1 - y);
  } else {
    // Coluna par: desce (linha 1 primeiro, linha 23 por último)
    return colBase + (y - 1);
  }
}

// Segue o ciclo Hamiltoniano: encontra o vizinho com o próximo índice no ciclo
Direction getNextCycleDirection() {
  Point head = snake[0];
  int myIdx = getCycleIndex(head.x, head.y);
  int nextIdx = (myIdx + 1) % (BOARD_SIZE * BOARD_SIZE);

  const Direction dirs[4] = { DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT };
  const int dx[4] = { 0, 0, -1, 1 };
  const int dy[4] = { -1, 1, 0, 0 };

  for (int i = 0; i < 4; i++) {
    int nx = head.x + dx[i];
    int ny = head.y + dy[i];
    if (nx >= 0 && nx < BOARD_SIZE && ny >= 0 && ny < BOARD_SIZE) {
      if (getCycleIndex(nx, ny) == nextIdx) {
        return dirs[i];
      }
    }
  }

  return direction;  // Nunca deve chegar aqui — ciclo sempre tem vizinho válido
}

// Verifica se uma célula está ocupada pelo corpo da cobra (exceto a cauda)
bool cellOccupiedExceptTail(int x, int y) {
  for (int i = 0; i < snakeLength - 1; i++) {
    if (snake[i].x == x && snake[i].y == y) return true;
  }
  return false;
}

// ── Flood Fill para área contígua (fallback de emergência) ─────────────────
int computeFloodFill(int startX, int startY) {
  for (int y = 0; y < BOARD_SIZE; y++) {
    for (int x = 0; x < BOARD_SIZE; x++) {
      s_visited[y][x] = false;
    }
  }

  for (int i = 0; i < snakeLength - 1; i++) {
    int sx = snake[i].x;
    int sy = snake[i].y;
    if (sx >= 0 && sx < BOARD_SIZE && sy >= 0 && sy < BOARD_SIZE) {
      s_visited[sy][sx] = true;
    }
  }

  s_visited[startY][startX] = true;
  s_bfsQueue[0] = { static_cast<int8_t>(startX), static_cast<int8_t>(startY) };
  int headIdx = 0;
  int tailIdx = 1;

  const int dx[4] = { 0, 0, -1, 1 };
  const int dy[4] = { -1, 1, 0, 0 };

  while (headIdx < tailIdx) {
    Point curr = s_bfsQueue[headIdx++];

    for (int i = 0; i < 4; i++) {
      int nx = curr.x + dx[i];
      int ny = curr.y + dy[i];

      if (nx >= 0 && nx < BOARD_SIZE && ny >= 0 && ny < BOARD_SIZE && !s_visited[ny][nx]) {
        s_visited[ny][nx] = true;
        s_bfsQueue[tailIdx++] = { static_cast<int8_t>(nx), static_cast<int8_t>(ny) };
      }
    }
  }

  return tailIdx;
}

// Fallback de emergência por Flood-Fill (só se o ciclo estiver bloqueado)
Direction getBestSurvivalMove() {
  Point head = snake[0];
  int maxSpace = -1;
  Direction bestDir = direction;

  const Direction dirs[4] = { DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT };
  const int dx[4] = { 0, 0, -1, 1 };
  const int dy[4] = { -1, 1, 0, 0 };

  for (int i = 0; i < 4; i++) {
    Direction d = dirs[i];
    if (isOpposite(direction, d)) continue;

    int nx = head.x + dx[i];
    int ny = head.y + dy[i];

    if (nx < 0 || nx >= BOARD_SIZE || ny < 0 || ny >= BOARD_SIZE) continue;

    if (cellOccupiedExceptTail(nx, ny)) continue;

    int space = computeFloodFill(nx, ny);
    if (space > maxSpace) {
      maxSpace = space;
      bestDir = d;
    }
  }

  return bestDir;
}

// ── Algoritmo Principal: Atalhos Rápidos (<250 pts) + Modo Fill Estrito (>=250 pts)
// Estratégia:
//   - Score < 250: Toma atalhos seguros no ciclo para pegar as maçãs rapidamente.
//   - Score >= 250: Entra em MODO FILL (Ciclo Hamiltoniano Estrito). A cobra para
//     de tomar atalhos e varre 100% das células em ordem perfeita até zerar o jogo.
bool runAdvancedAI() {
  Point head = snake[0];
  if (head.x == food.x && head.y == food.y) return false;

  // 1. MODO FILL (>= 300 pontos): Varredura sequencial perfeita via Ciclo Hamiltoniano
  if (score >= 300) {
    Direction cycleDir = getNextCycleDirection();
    const int cdx[4] = { 0, 0, -1, 1 };
    const int cdy[4] = { -1, 1, 0, 0 };
    int cnx = head.x + cdx[cycleDir];
    int cny = head.y + cdy[cycleDir];

    if (cnx >= 0 && cnx < BOARD_SIZE && cny >= 0 && cny < BOARD_SIZE &&
        !cellOccupiedExceptTail(cnx, cny)) {
      setDirection(cycleDir);
      return true;
    }
  }

  // 2. MODO ATALHOS RÁPIDOS (< 250 pontos): Caça maçãs com atalhos seguros
  const int N = BOARD_SIZE * BOARD_SIZE;
  int headIdx = getCycleIndex(head.x, head.y);
  int tailIdx = getCycleIndex(snake[snakeLength - 1].x, snake[snakeLength - 1].y);
  int foodIdx = getCycleIndex(food.x, food.y);

  // Distância da cabeça até a cauda no sentido do ciclo (= espaço livre)
  int distHeadToTail = (tailIdx - headIdx + N) % N;
  if (distHeadToTail == 0) distHeadToTail = N;

  const Direction dirs[4] = { DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT };
  const int dx[4] = { 0, 0, -1, 1 };
  const int dy[4] = { -1, 1, 0, 0 };

  Direction bestDir = direction;
  int bestDistToFood = N + 1;
  bool foundMove = false;

  for (int i = 0; i < 4; i++) {
    int nx = head.x + dx[i];
    int ny = head.y + dy[i];

    if (nx < 0 || nx >= BOARD_SIZE || ny < 0 || ny >= BOARD_SIZE) continue;
    if (cellOccupiedExceptTail(nx, ny)) continue;

    int neighborIdx = getCycleIndex(nx, ny);

    // Distância da cabeça até este vizinho no sentido do ciclo
    int distToNeighbor = (neighborIdx - headIdx + N) % N;

    // Zona segura: vizinho deve estar entre cabeça e cauda na ordem do ciclo
    if (distToNeighbor > 0 && distToNeighbor <= distHeadToTail) {
      int distToFood = (foodIdx - neighborIdx + N) % N;

      if (distToFood < bestDistToFood) {
        bestDistToFood = distToFood;
        bestDir = dirs[i];
        foundMove = true;
      }
    }
  }

  if (foundMove) {
    setDirection(bestDir);
    return true;
  }

  // 3. Fallback de emergência (se o ciclo estiver bloqueado)
  Direction survivalDir = getBestSurvivalMove();
  setDirection(survivalDir);
  return true;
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

void winGame() {
  gameRunning = false;
  gamePaused = false;
  gameOver = false;
  gameWon = true;
  if (score > bestScore) bestScore = score;
  ledGameOver();
  broadcastGameEvent(EVT_VICTORY);
  broadcastFullState();
}

void spawnFood() {
  int freeCells = BOARD_SIZE * BOARD_SIZE - snakeLength;
  if (freeCells <= 0) {
    winGame();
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
  int centerY = BOARD_SIZE / 2;

  snakeLength = 4;
  snake[0] = {3, static_cast<int8_t>(centerY)}; // Cabeça no x=3
  snake[1] = {2, static_cast<int8_t>(centerY)};
  snake[2] = {1, static_cast<int8_t>(centerY)};
  snake[3] = {0, static_cast<int8_t>(centerY)}; // Cauda encostada na parede esquerda (x=0)

  direction = DIR_RIGHT;
  pendingDirection = DIR_RIGHT;
  score = 0;
  gameRunning = false;
  gamePaused = false;
  gameOver = false;
  gameWon = false;
  lastStepMs = millis();

  spawnFood();
  ledReady();
  broadcastGameEvent(EVT_RESET);
  broadcastFullState(); // Após reset, re-sincroniza todos os clientes
}

void startGame() {
  if (gameOver || gameWon) resetGame();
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
  if (gameOver || gameWon || isOpposite(direction, next)) return;
  pendingDirection = next;
  if (!gameRunning) startGame();
}

unsigned long currentStepMs() {
  return stepSpeedMs;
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
  if (!gameRunning || gamePaused || gameOver || gameWon) return;

  unsigned long now = millis();
  if (now - lastStepMs < currentStepMs()) return;
  lastStepMs = now;

  // Se o modo IA estiver ativo, executa o algoritmo de IA avançado (A* + Segurança + Tail-Following + Flood-Fill)
  if (aiMode) {
    runAdvancedAI();
  }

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
    
    // Modo Reverso: inverte a cobra após crescer
    if (reverseMode && snakeLength > 1) {
      for (int i = 0; i < snakeLength / 2; i++) {
        Point temp = snake[i];
        snake[i] = snake[snakeLength - 1 - i];
        snake[snakeLength - 1 - i] = temp;
      }
      // Nova direção aponta do pescoço (snake[1]) para a nova cabeça (snake[0])
      if (snake[0].x > snake[1].x) pendingDirection = DIR_RIGHT;
      else if (snake[0].x < snake[1].x) pendingDirection = DIR_LEFT;
      else if (snake[0].y > snake[1].y) pendingDirection = DIR_DOWN;
      else if (snake[0].y < snake[1].y) pendingDirection = DIR_UP;
      
      direction = pendingDirection; // Atualiza direção atual imediatamente
    }
  }

  // PROTOCOLO 100% FULL-STATE:
  // Envia o estado completo exato no momento em que a cobra anda.
  // Limita a ~30fps (33ms) para não sobrecarregar o WiFi em velocidades extremas (<33ms).
  unsigned long currentMs = millis();
  if (stepSpeedMs >= 33 || (currentMs - lastPeriodicSyncMs >= 33)) {
    lastPeriodicSyncMs = currentMs;
    broadcastFullState();
  }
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

  Serial.println("\nModo Access Point iniciado.");
  Serial.print("SSID: "); Serial.println(AP_SSID);
  Serial.print("Senha: "); Serial.println(AP_PASSWORD);
  Serial.print("IP do AP: "); Serial.println(WiFi.softAPIP());
}

void connectToWiFiOrStartAP() {
  startSoftAP();
}

void printAccessLinks() {
  Serial.println("\n===== SNAKE ESP32 =====");
  Serial.print("Rede criada pelo ESP32: "); Serial.println(AP_SSID);
  Serial.print("Acesse: http://"); Serial.println(WiFi.softAPIP());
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
    .main-layout {
      display: flex; flex-direction: row; align-items: center; justify-content: center;
      gap: 16px; width: 100%; max-width: 780px; height: 100%; height: 100dvh;
      padding: 10px;
    }
    .controls-panel {
      background: #0f172a; border: 1px solid #334155; border-radius: 12px;
      padding: 14px 16px; color: #94a3b8; font-size: 0.82rem;
      display: flex; flex-direction: column; gap: 8px; min-width: 220px;
      box-shadow: 0 4px 12px rgba(0, 0, 0, 0.4); flex-shrink: 0;
    }
    .controls-panel h3 {
      color: #38bdf8; font-size: 0.95rem; margin-bottom: 2px;
      border-bottom: 1px solid #334155; padding-bottom: 6px; font-weight: 700;
    }
    .cmd-item { display: flex; align-items: center; justify-content: space-between; gap: 8px; }
    .cmd-key {
      background: #1e293b; color: #f8fafc; border: 1px solid #475569;
      border-radius: 4px; padding: 2px 6px; font-family: monospace; font-size: 0.75rem;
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
      width: 100%; display: grid; grid-template-columns: repeat(4, 1fr); gap: 6px; flex-shrink: 0;
    }
    button {
      background: #1e293b; color: #f8fafc; border: 1px solid #334155; padding: 8px 10px; border-radius: 8px;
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
    @media (max-width: 768px), (pointer: coarse), (hover: none) {
      .controls-panel { display: none !important; }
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
  <div class="main-layout">
    <aside class="controls-panel">
      <h3>🎮 Comandos</h3>
      <div class="cmd-item"><span>Mover Cobra</span><kbd class="cmd-key">Setas / WASD</kbd></div>
      <div class="cmd-item"><span>Iniciar / Pausar</span><kbd class="cmd-key">Espaço</kbd></div>
      <div class="cmd-item"><span>Dificuldade</span><kbd class="cmd-key">Enter</kbd></div>
      <div class="cmd-item"><span>Alternar IA</span><kbd class="cmd-key">Ctrl</kbd></div>
      <div class="cmd-item"><span>Modo Reverso</span><kbd class="cmd-key">Tab</kbd></div>
      <div class="cmd-item"><span>Modo Leve / Normal</span><kbd class="cmd-key">Shift</kbd></div>
      <div class="cmd-item"><span>Pausar Jogo</span><kbd class="cmd-key">P</kbd></div>
      <div class="cmd-item"><span>Reiniciar Jogo</span><kbd class="cmd-key">R</kbd></div>
    </aside>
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
      <button id="btnAI" onclick="sendControl('toggle_ai')">IA: OFF</button>
      <button id="btnSpeed" onclick="cycleSpeedBtn()" style="grid-column: span 2; background: #1e293b; color: #38bdf8; border-color: #38bdf8; padding: 6px;">Velocidade: Normal (100ms)</button>
      <button id="btnReverse" onclick="sendControl('toggle_reverse')" style="grid-column: span 2; background: #1e293b; color: #a855f7; border-color: #a855f7; padding: 6px;">Modo Reverso: OFF</button>
      <button id="btnLite" onclick="toggleLiteMode()" style="grid-column: span 4; background: #1e293b; color: #4ade80; border-color: #22c55e; padding: 6px; margin-top: 2px;">Render: ULTRA LEVE (ON)</button>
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
    const EVT_VICTORY  = 0x05;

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
    let gameWon     = false;
    let reverseMode = false;

    const SPEEDS = [
      { name: 'Fácil (150ms)', val: 150, color: '#22c55e' },
      { name: 'Normal (100ms)', val: 100, color: '#38bdf8' },
      { name: 'Difícil (50ms)', val: 50, color: '#f97316' },
      { name: 'Impossível (10ms)', val: 10, color: '#ef4444' }
    ];
    let speedIdx = 1; // Normal (100ms)

    // Ao clicar no botão da tela: alterna por TODAS as 4 velocidades (incluindo Impossível)
    function cycleSpeedBtn() {
      speedIdx = (speedIdx + 1) % SPEEDS.length;
      const s = SPEEDS[speedIdx];
      sendControl('speed:' + s.val);
      updateSpeedButton();
    }

    // Ao pressionar ENTER no teclado: navega apenas pelas velocidades seguras (NUNCA Impossível)
    function cycleSpeedEnter() {
      if (speedIdx >= 2) {
        speedIdx = 0; // Volta para Fácil (150ms)
      } else {
        speedIdx++;
      }
      const s = SPEEDS[speedIdx];
      sendControl('speed:' + s.val);
      updateSpeedButton();
    }

    function updateSpeedButton() {
      const btn = document.getElementById('btnSpeed');
      if (btn) {
        const s = SPEEDS[speedIdx];
        btn.textContent = 'Velocidade: ' + s.name;
        btn.style.color = s.color;
        btn.style.borderColor = s.color;
      }
    }

    let foodPhase   = 0;
    let ws;
    let needsRedraw = true;
    let lastSyncRequestMs = 0;

    // =========================================================================
    // WEBSOCKET — PROTOCOLO BINÁRIO
    // =========================================================================
    function initWebSocket() {
      ws = new WebSocket('ws://' + location.hostname + ':81/');
      ws.binaryType = 'arraybuffer'; // Receber como ArrayBuffer, não Blob

      ws.onopen  = () => { console.log('[WS] Conectado'); requestSync(); };
      ws.onclose = () => { console.log('[WS] Desconectado. Reconectando em 1s...'); setTimeout(initWebSocket, 1000); };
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
        } catch (err) {
          console.error('[WS Error] Falha ao processar mensagem, solicitando sync:', err);
          requestSync();
        }
      };
    }

    // MSG_FULL_STATE: [0x01][flags][score_lo][score_hi][best_lo][best_hi][food_x][food_y][len_lo][len_hi] + len*2 bytes de cobra
    // flags: bit0=gameRunning, bit1=gamePaused, bit2=gameOver, bits3-4=direction, bit5=aiMode
    function parseFullState(view) {
      if (view.byteLength < 10) return;
      const flags  = view.getUint8(1);
      gameRunning  = !!(flags & 0x01);
      gamePaused   = !!(flags & 0x02);
      gameOver     = !!(flags & 0x04);
      gameWon      = !!(flags & 0x40);
      reverseMode  = !!(flags & 0x80);
      direction    = (flags >> 3) & 0x03;
      const aiMode = !!(flags & 0x20);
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
      const btnAI = document.getElementById('btnAI');
      if (btnAI) {
        btnAI.textContent = aiMode ? 'IA: ON' : 'IA: OFF';
        btnAI.classList.toggle('btn-primary', aiMode);
      }
      const btnRev = document.getElementById('btnReverse');
      if (btnRev) {
        btnRev.textContent = reverseMode ? 'Modo Reverso: ON' : 'Modo Reverso: OFF';
        btnRev.classList.toggle('btn-primary', reverseMode);
      }
      updateHUD();
      updateOverlay();
      needsRedraw = true;
    }

    // MSG_DELTA_MOVE: [0x02][dir] — cobra andou sem comer
    function parseDeltaMove(view) {
      if (!gameRunning || gamePaused || gameOver || gameWon) {
        requestSync(); // Estado local fora de sincronia — solicitar re-sync
        return;
      }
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
      needsRedraw = true;
    }

    // MSG_DELTA_EAT: [0x03][dir][food_x][food_y] — cobra comeu, inclui nova posição da comida
    function parseDeltaEat(view) {
      if (!gameRunning || gamePaused || gameOver || gameWon) {
        requestSync(); // Estado local fora de sincronia — solicitar re-sync
        return;
      }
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
      needsRedraw = true;
    }

    // MSG_GAME_EVENT: [0x04][event][score_lo][score_hi]
    function parseGameEvent(view) {
      if (view.byteLength < 2) return;
      const evt = view.getUint8(1);
      if (view.byteLength >= 4) {
        score = view.getUint8(2) | (view.getUint8(3) << 8);
      } else if (view.byteLength >= 3) {
        score = view.getUint8(2);
      }

      if (evt === EVT_RESET) {
        gameRunning = false; gamePaused = false; gameOver = false; gameWon = false;
        score = 0;
      } else if (evt === EVT_START) {
        gameRunning = true; gamePaused = false; gameOver = false; gameWon = false;
      } else if (evt === EVT_PAUSE) {
        gamePaused = true;
      } else if (evt === EVT_RESUME) {
        gamePaused = false;
      } else if (evt === EVT_GAMEOVER) {
        gameRunning = false; gameOver = true; gameWon = false;
        if (score > bestScore) bestScore = score;
      } else if (evt === EVT_VICTORY) {
        gameRunning = false; gameOver = false; gameWon = true;
        if (score > bestScore) bestScore = score;
      }

      updateHUD();
      updateOverlay();
      needsRedraw = true;
    }

    // =========================================================================
    // ENVIO DE COMANDOS AO ESP32 (texto simples — mesma API anterior)
    // =========================================================================
    function sendDir(dir)   { if (ws && ws.readyState === WebSocket.OPEN) ws.send('dir:' + dir); }
    function sendControl(a) { if (ws && ws.readyState === WebSocket.OPEN) ws.send('action:' + a); }

    // Solicita re-sincronização completa ao ESP32
    function requestSync() {
      const now = Date.now();
      if (now - lastSyncRequestMs < 1000) return; // Debounce: max 1 sync/segundo
      lastSyncRequestMs = now;
      if (ws && ws.readyState === WebSocket.OPEN) ws.send('sync');
    }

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
      if (gameWon) {
        overlay.classList.remove('hidden');
        document.getElementById('ovTitle').textContent = '🏆 VOCÊ VENCEU! 🏆';
        document.getElementById('ovSub').textContent   = 'Incrível! Tabuleiro 100% preenchido (' + score + ' pontos)!';
      } else if (gameOver) {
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
    let liteMode = true;
    let hasCustomBg = false;

    function toggleLiteMode() {
      liteMode = !liteMode;
      const btn = document.getElementById('btnLite');
      if (btn) {
        btn.textContent = liteMode ? 'Render: ULTRA LEVE (ON)' : 'Render: NORMAL (Clique para Modo Leve)';
        btn.style.borderColor = liteMode ? '#22c55e' : '#38bdf8';
        btn.style.color = liteMode ? '#4ade80' : '#38bdf8';
      }
      drawBoard();
    }

    function drawBoard() {
      ctx.clearRect(0, 0, canvas.width, canvas.height);

      // Na Tela Inicial (quando o jogo não está rodando, nem game over, nem vitória):
      // Mantém o canvas 100% transparente para exibir o GIF animado no tabuleiro!
      if (!gameRunning && !gameOver && !gameWon) {
        return;
      }

      if (liteMode) {
        // ── RENDERIZADOR ULTRA LEVE (ZERO GLOW, ZERO FILTROS, DESEMPENHO MÁXIMO) ──
        ctx.fillStyle = '#020617';
        ctx.fillRect(0, 0, canvas.width, canvas.height);

        if (snake.length === 0) return;

        // Comida simples (quadrado vermelho sólido)
        ctx.fillStyle = '#ef4444';
        ctx.fillRect(food.x * CS + 2, food.y * CS + 2, CS - 4, CS - 4);

        // Corpo da cobra (quadrados simples azuis)
        ctx.fillStyle = '#38bdf8';
        for (let i = 1; i < snake.length; i++) {
          ctx.fillRect(snake[i].x * CS + 1, snake[i].y * CS + 1, CS - 2, CS - 2);
        }

        // Cabeça da cobra (Amarelo Ouro bem destacado)
        ctx.fillStyle = '#facc15';
        ctx.fillRect(snake[0].x * CS + 1, snake[0].y * CS + 1, CS - 2, CS - 2);
        return;
      }

      // Modo Normal: Durante o jogo, usa fundo escuro padrão #020617
      ctx.fillStyle = '#020617';
      ctx.fillRect(0, 0, canvas.width, canvas.height);

      // ── GRADE DETALHADA (OTIMIZADA: BATCHING 625 CHAMADAS -> 2 CHAMADAS) ─────
      ctx.lineWidth = 0.4;
      ctx.strokeStyle = 'rgba(56, 189, 248, 0.08)';
      ctx.beginPath();
      for (let i = 0; i <= BOARD; i++) {
        ctx.moveTo(i * CS, 0); ctx.lineTo(i * CS, canvas.height);
        ctx.moveTo(0, i * CS); ctx.lineTo(canvas.width, i * CS);
      }
      ctx.stroke();

      // Intersecções agrupadas em uma única chamada fill()
      ctx.fillStyle = 'rgba(56, 189, 248, 0.12)';
      ctx.beginPath();
      for (let r = 0; r <= BOARD; r += 4) {
        for (let c = 0; c <= BOARD; c += 4) {
          ctx.rect(c * CS - 1, r * CS - 1, 2, 2);
        }
      }
      ctx.fill();

      if (snake.length === 0) return;

      // ── COMIDA (GRADIENTE RADIAL SEM SHADOWBLUR) ────────────────────────────
      foodPhase = (foodPhase + 0.07) % (Math.PI * 2);
      const pulse = Math.sin(foodPhase);
      const fx = (food.x + 0.5) * CS;
      const fy = (food.y + 0.5) * CS;
      const fr = CS * 0.38 + pulse * 1.0;

      if (food.x >= 0 && food.y >= 0) {
        const foodGlow = ctx.createRadialGradient(fx, fy, fr * 0.2, fx, fy, fr * 1.4);
        foodGlow.addColorStop(0, '#ff4d6d');
        foodGlow.addColorStop(0.7, '#e11d48');
        foodGlow.addColorStop(1, 'rgba(225, 29, 72, 0)');

        ctx.fillStyle = foodGlow;
        ctx.beginPath(); ctx.arc(fx, fy, fr * 1.4, 0, Math.PI * 2); ctx.fill();

        ctx.fillStyle = '#ffffff';
        ctx.beginPath(); ctx.arc(fx - fr * 0.25, fy - fr * 0.25, fr * 0.22, 0, Math.PI * 2); ctx.fill();
      }

      // ── COBRA CORPO (ZERO ALOCAÇÕES / EXTREMAMENTE RÁPIDO) ──────────────────
      const head = snake[0];
      const neck = snake.length > 1 ? snake[1] : { x: head.x - 1, y: head.y };
      const dx = head.x - neck.x;
      const dy = head.y - neck.y;
      const angle = Math.atan2(dy, dx);

      ctx.fillStyle = '#0284c7';
      for (let i = snake.length - 1; i >= 1; i--) {
        const pt = snake[i];
        ctx.fillRect(pt.x * CS + 1, pt.y * CS + 1, CS - 2, CS - 2);
      }

      // ── CABEÇA (CÁPSULA ROTACIONADA + OLHOS + LÍNGUA SEM SHADOWBLUR) ──────────
      const hx = head.x * CS;
      const hy = head.y * CS;
      const hw = CS;

      ctx.save();
      ctx.translate(hx + hw / 2, hy + hw / 2);
      ctx.rotate(angle);

      const hg = ctx.createLinearGradient(-hw / 2, -hw / 2, hw / 2, hw / 2);
      hg.addColorStop(0, '#38bdf8');
      hg.addColorStop(1, '#0284c7');
      ctx.fillStyle = hg;
      const hr = hw * 0.35;
      ctx.beginPath();
      if (ctx.roundRect) {
        ctx.roundRect(-hw / 2 + 1, -hw / 2 + 1, hw - 2, hw - 2, [hr * 0.5, hr, hr, hr * 0.5]);
      } else {
        ctx.rect(-hw / 2 + 1, -hw / 2 + 1, hw - 2, hw - 2);
      }
      ctx.fill();

      // Olhos
      ctx.fillStyle = '#ffffff';
      [[-0.15, -0.25], [-0.15, 0.25]].forEach(([ex, ey]) => {
        const eyeX = hw * ex;
        const eyeY = hw * ey;
        ctx.beginPath(); ctx.arc(eyeX, eyeY, hw * 0.14, 0, Math.PI * 2); ctx.fill();
        ctx.fillStyle = '#0f172a';
        ctx.beginPath(); ctx.arc(eyeX + hw * 0.03, eyeY, hw * 0.07, 0, Math.PI * 2); ctx.fill();
        ctx.fillStyle = '#ffffff';
      });

      // Língua animada
      if (Math.sin(foodPhase * 3) > -0.2) {
        ctx.strokeStyle = '#f43f5e'; ctx.lineWidth = 1.5; ctx.lineCap = 'round';
        const tongueBase = hw / 2 - hw * 0.04;
        const tongueLen  = hw * 0.25;
        ctx.beginPath(); ctx.moveTo(tongueBase, 0); ctx.lineTo(tongueBase + tongueLen * 0.6, 0); ctx.stroke();
        ctx.beginPath(); ctx.moveTo(tongueBase + tongueLen * 0.6, 0); ctx.lineTo(tongueBase + tongueLen, -hw * 0.1); ctx.stroke();
        ctx.beginPath(); ctx.moveTo(tongueBase + tongueLen * 0.6, 0); ctx.lineTo(tongueBase + tongueLen,  hw * 0.1); ctx.stroke();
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

      // Enter para alternar a dificuldade (Fácil -> Normal -> Difícil, NUNCA Impossível)
      if (e.code === 'Enter' || e.key === 'Enter') {
        if (!e.repeat) {
          e.preventDefault();
          cycleSpeedEnter();
        }
      }

      // Ctrl para Ligar/Desligar o Bot IA
      if (e.key === 'Control' || e.code === 'ControlLeft' || e.code === 'ControlRight') {
        if (!e.repeat) {
          e.preventDefault();
          sendControl('toggle_ai');
        }
      }

      // Tab para Ligar/Desligar o Modo Reverso
      if (e.key === 'Tab' || e.code === 'Tab') {
        if (!e.repeat) {
          e.preventDefault();
          sendControl('toggle_reverse');
        }
      }

      // Shift para Alternar Modo Leve / Normal
      if (e.key === 'Shift' || e.code === 'ShiftLeft' || e.code === 'ShiftRight') {
        if (!e.repeat) {
          e.preventDefault();
          toggleLiteMode();
        }
      }
    });

    // Aplica imagem de fundo ao body e ao board-container via /bg
    fetch('/bg').then(r => r.text()).then(bg => {
      bg = bg.replace(/\s+/g, '');
      if (bg.length > 10) {
        hasCustomBg = true;
        // Auto-formata para Data URI caso o prefixo data: esteja ausente
        if (!bg.startsWith('data:') && !bg.startsWith('http') && !bg.startsWith('url(') && !bg.startsWith('/')) {
          if (bg.startsWith('R0lGOD')) {
            bg = 'data:image/gif;base64,' + bg;
          } else if (bg.startsWith('iVBORw')) {
            bg = 'data:image/png;base64,' + bg;
          } else if (bg.startsWith('/9j/')) {
            bg = 'data:image/jpeg;base64,' + bg;
          } else {
            bg = 'data:image/gif;base64,' + bg;
          }
        }

        let bgUrl = bg;
        if (!bgUrl.startsWith('url(')) {
          bgUrl = `url("${bgUrl}")`;
        }

        // Aplica a imagem de fundo GIF apenas no tabuleiro (grid 24x24)
        const bc = document.querySelector('.board-container');
        if (bc) {
          bc.style.backgroundImage    = bgUrl;
          bc.style.backgroundSize     = 'cover';
          bc.style.backgroundPosition = 'center';
          bc.style.backgroundRepeat   = 'no-repeat';
        }

        const overlay = document.getElementById('overlay');
        if (overlay) {
          overlay.style.background = 'rgba(15, 23, 42, 0.45)';
        }

        drawBoard();
      }
    }).catch(()=>{});

    // Loop de animação local
    function animLoop() {
      if (needsRedraw) {
        needsRedraw = false;
        drawBoard();
      } else if (gameRunning && !gamePaused && !gameOver && snake.length > 0) {
        if (!liteMode) {
          drawBoard();
        }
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
                  ((uint8_t)direction << 3) |
                  (aiMode      ? 0x20 : 0) |
                  (gameWon     ? 0x40 : 0) |
                  (reverseMode ? 0x80 : 0);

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
                  ((uint8_t)direction << 3) |
                  (aiMode      ? 0x20 : 0) |
                  (gameWon     ? 0x40 : 0) |
                  (reverseMode ? 0x80 : 0);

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

// ──────────────────────────────────────────────────────────────────────────────
// PROTOCOLO 100% FULL-STATE (substitui protocolo de deltas)
// ──────────────────────────────────────────────────────────────────────────────
// Deltas desativados: o protocolo full-state envia o estado completo a cada
// game step (via loop principal). Isso elimina 100% das dessincronias porque
// cada mensagem é um snapshot completo e independente — não importa se
// mensagens anteriores foram perdidas pelo WiFi.
// As funções abaixo são mantidas como no-ops para não quebrar chamadas existentes.
void broadcastDeltaMove(Direction dir) { (void)dir; }
void broadcastDeltaEat(Direction dir)  { (void)dir; }

// Evento de jogo (4 bytes: tipo + evento + score_lo + score_hi)
void broadcastGameEvent(uint8_t evt) {
  if (webSocket.connectedClients() == 0) return; // Sem clientes — não envia
  uint8_t buf[4];
  buf[0] = MSG_GAME_EVENT;
  buf[1] = evt;
  buf[2] = (uint8_t)(score & 0xFF);
  buf[3] = (uint8_t)((score >> 8) & 0xFF);
  webSocket.broadcastBIN(buf, 4);
}

// ============================================================================
// WEBSOCKET — HANDLER DE EVENTOS
// ============================================================================
void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  if (type == WStype_CONNECTED) {
    Serial.printf("\xF0\x9F\x94\x8C [WS] Cliente #%u conectado\n", num);
    // Novo cliente conectado: envia o estado completo apenas para ele
    broadcastFullStateTo(num);

  } else if (type == WStype_DISCONNECTED) {
    Serial.printf("\xF0\x9F\x94\x8C [WS] Cliente #%u desconectado\n", num);

  } else if (type == WStype_TEXT) {
    // Comandos de controle chegam como texto
    char* text = (char*)payload;

    if (strncmp(text, "dir:", 4) == 0) {
      char* dir = text + 4;
      Serial.printf("➡️ [INPUT WEB] Direção: %s\n", dir);
      if (strcmp(dir, "up") == 0)         setDirection(DIR_UP);
      else if (strcmp(dir, "down") == 0)  setDirection(DIR_DOWN);
      else if (strcmp(dir, "left") == 0)  setDirection(DIR_LEFT);
      else if (strcmp(dir, "right") == 0) setDirection(DIR_RIGHT);

    } else if (strncmp(text, "action:", 7) == 0) {
      char* action = text + 7;
      Serial.printf("🎮 [INPUT WEB] Ação: %s\n", action);
      if (strcmp(action, "start") == 0)        startGame();
      else if (strcmp(action, "pause") == 0)   pauseGame();
      else if (strcmp(action, "restart") == 0) { resetGame(); }
      else if (strcmp(action, "toggle_ai") == 0) {
        aiMode = !aiMode;
        Serial.printf("🤖 [IA] Modo IA alterado para: %s\n", aiMode ? "LIGADO (ON)" : "DESLIGADO (OFF)");
      } else if (strcmp(action, "toggle_reverse") == 0) {
        reverseMode = !reverseMode;
        Serial.printf("🔄 [REVERSO] Modo alterado para: %s\n", reverseMode ? "LIGADO (ON)" : "DESLIGADO (OFF)");
        broadcastFullState();
      } else if (strncmp(action, "speed:", 6) == 0) {
        int spd = atoi(action + 6);
        if (spd >= 5 && spd <= 500) {
          stepSpeedMs = static_cast<unsigned long>(spd);
          Serial.printf("⚡ [VELOCIDADE] Alterada para: %u ms\n", stepSpeedMs);
        }
      }

    } else if (strcmp(text, "sync") == 0) {
      Serial.println("🔄 [SYNC] Re-sincronização solicitada pelo cliente.");
      broadcastFullStateTo(num);
    }
  }
}

// ============================================================================
// HANDLER HTTP
// ============================================================================
void handleRoot() {
  // Envia HTML em pedaços de 1KB para não bloquear o loop() por muito tempo
  const size_t htmlLen = sizeof(HTML_PAGE) - 1;
  server.setContentLength(htmlLen);
  server.send(200, "text/html", "");
  const size_t CHUNK = 1024;
  for (size_t i = 0; i < htmlLen; i += CHUNK) {
    size_t n = htmlLen - i;
    if (n > CHUNK) n = CHUNK;
    server.sendContent_P(HTML_PAGE + i, n);
    yield(); // Cede CPU entre chunks para não travar WiFi/WebSocket
  }
}

void handleBg() {
  server.send_P(200, "text/plain", BACKGROUND_BASE64);
}

// ============================================================================
// SETUP DA PLACA (ARDUINO / ESP32-C3)
// ============================================================================
void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0); // Evita travamento na Serial CDC Nativa do ESP32-C3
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

  connectToWiFiOrStartAP();
  resetGame();

  // Desativa a economia de energia do Wi-Fi para evitar picos de latência (travadinhas)
  WiFi.setSleep(false);

  // Configuração das rotas HTTP
  server.on("/", handleRoot);
  server.on("/bg", handleBg);
  server.begin();

  // Configuração do WebSocket
  webSocket.begin();
  webSocket.onEvent(webSocketEvent);

  // Heartbeat: ping a cada 2s, espera pong por 5s, 1 tentativa.
  // Detecta clientes mortos em ~7s e os desconecta, evitando que
  // broadcastBIN() trave o loop() tentando enviar dados para conexões mortas.
  webSocket.enableHeartbeat(2000, 5000, 1);

  Serial.println("Servidor HTTP e WebSocket iniciados.");
  printAccessLinks();
}

// ============================================================================
// LOOP PRINCIPAL (ARDUINO / ESP32-C3)
// ============================================================================
void loop() {
  server.handleClient();
  webSocket.loop();

  // No modo IA, desativa leitura de botões físicos e animação de LED para focar 100% da CPU
  if (!aiMode) {
    readPhysicalButtons();
    updateLed();
  }

  updateGame();
  yield(); // Cede CPU ao RTOS/WiFi stack sem bloqueio (delay(1) causava starvation)

  // Re-sync de segurança (Fallback):
  // Como o updateGame() agora envia o estado exatamente quando a cobra anda,
  // este timer de 2s serve apenas para garantir que clientes recém-conectados
  // ou que perderam pacotes isolados voltem ao normal rapidamente.
  unsigned long now = millis();
  if (gameRunning && webSocket.connectedClients() > 0) {
    if (now - lastPeriodicSyncMs >= 2000) {
      lastPeriodicSyncMs = now;
      broadcastFullState();
    }
  }

  // Log periódico de memória (a cada 3 segundos)
  static unsigned long lastHeapLogMs = 0;
  if (now - lastHeapLogMs >= 3000) {
    lastHeapLogMs = now;
    uint32_t freeHeap = ESP.getFreeHeap();
    uint32_t totalHeap = ESP.getHeapSize();
    uint32_t usedHeap = totalHeap - freeHeap;
    float usedPct = (float)usedHeap / totalHeap * 100.0f;

    Serial.printf("[MEMÓRIA] Usada: %u KB / %u KB (%.1f%%) | Livre: %u KB | Mínimo Histórico: %u KB\n",
                  usedHeap / 1024, totalHeap / 1024, usedPct, freeHeap / 1024, ESP.getMinFreeHeap() / 1024);
  }
}
