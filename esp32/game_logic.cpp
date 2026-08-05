#include "game_logic.h"
#include "led_control.h"
#include "ai_bot.h"
#include "network_manager.h"
#include <Preferences.h>

static Preferences s_prefs;

// Carrega o recorde salvo no NVS (flash não-volátil). Chamado em resetGame().
static void loadBestScore() {
  s_prefs.begin("snake", true);  // read-only
  bestScore = s_prefs.getInt("best", 0);
  s_prefs.end();
}

// Salva o novo recorde no NVS se score > bestScore.
static void saveBestScore() {
  s_prefs.begin("snake", false);
  s_prefs.putInt("best", bestScore);
  s_prefs.end();
}

Point snake[MAX_SNAKE_LENGTH];
Point food;
int snakeLength = 4;
int score = 0;
int bestScore = 0;
unsigned long stepSpeedMs = 100;

Direction direction = DIR_RIGHT;
Direction pendingDirection = DIR_RIGHT;

bool gameRunning = false;
bool gamePaused  = false;
bool gameOver    = false;
bool gameWon     = false;
bool reverseMode = false;

unsigned long lastStepMs       = 0;
unsigned long lastPeriodicSyncMs  = 0;

// ============================================================================
// GRID DE OCUPAÇÃO — O(1) lookup para células ocupadas pela cobra
// 576 bytes (24×24 bools). Deve ser reconstruído após qualquer mudança na cobra.
// ============================================================================
static bool s_occupiedGrid[BOARD_SIZE][BOARD_SIZE];

// Reconstrói o grid a partir do array snake[] atual.
// Chamado em resetGame() e em updateGame() após cada passo.
void rebuildOccupiedGrid() {
  memset(s_occupiedGrid, 0, sizeof(s_occupiedGrid));
  for (int i = 0; i < snakeLength; i++) {
    s_occupiedGrid[snake[i].y][snake[i].x] = true;
  }
}

bool samePoint(Point a, Point b) {
  return a.x == b.x && a.y == b.y;
}

bool isOpposite(Direction current, Direction next) {
  return (current == DIR_UP    && next == DIR_DOWN)  ||
         (current == DIR_DOWN  && next == DIR_UP)    ||
         (current == DIR_LEFT  && next == DIR_RIGHT) ||
         (current == DIR_RIGHT && next == DIR_LEFT);
}

// O(1): consulta diretamente o grid de ocupação.
// Fallback seguro: retorna false para coords fora do tabuleiro.
bool cellHasSnake(int x, int y) {
  if (x < 0 || x >= BOARD_SIZE || y < 0 || y >= BOARD_SIZE) return false;
  return s_occupiedGrid[y][x];
}

void winGame() {
  gameRunning = false;
  gamePaused = false;
  gameOver = false;
  gameWon = true;
  if (score > bestScore) {
    bestScore = score;
    saveBestScore(); // Persiste novo recorde no NVS
  }
  ledGameOver();
  broadcastGameEvent(EVT_VICTORY);
  broadcastFullState();
}

void spawnFood() {
  // Coleta todas as células livres em um único passo O(BOARD_SIZE²).
  // Usa o grid de ocupação (O(1) por célula) em vez de cellHasSnake() O(n).
  static Point freeBuf[BOARD_SIZE * BOARD_SIZE];
  int freeCount = 0;

  for (int y = 0; y < BOARD_SIZE; y++) {
    for (int x = 0; x < BOARD_SIZE; x++) {
      if (!s_occupiedGrid[y][x]) {
        freeBuf[freeCount++] = {static_cast<int8_t>(x), static_cast<int8_t>(y)};
      }
    }
  }

  if (freeCount <= 0) {
    winGame();
    return;
  }

  food = freeBuf[random(freeCount)];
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

  loadBestScore();           // Restaura recorde do NVS ao reiniciar
  rebuildOccupiedGrid();     // Sincroniza o grid com a posição inicial da cobra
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
  if (score > bestScore) {
    bestScore = score;
    saveBestScore(); // Persiste novo recorde no NVS
  }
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

  // Se o modo IA estiver ativo, executa o algoritmo de IA avançado
  if (aiMode) {
    s_aiStartMs = millis(); // Garante o tempo inicial do orçamento da IA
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

  rebuildOccupiedGrid(); // Mantém o grid sincronizado após cada passo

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
      rebuildOccupiedGrid(); // Sincroniza o grid após inversão do array snake[]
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
