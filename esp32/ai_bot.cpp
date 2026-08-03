#include "ai_bot.h"
#include "game_logic.h"

bool aiMode = false;

// Orçamento máximo de CPU por tick da IA (em milissegundos)
static const unsigned long AI_TIME_BUDGET_MS = 30;
unsigned long s_aiStartMs = 0;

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

inline bool aiTimedOut() {
  return (millis() - s_aiStartMs) >= AI_TIME_BUDGET_MS;
}

// ── BFS de Acessibilidade (O(n)) ───────────────────────────────────────────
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
    if ((++iterations & 63) == 0) yield();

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
bool isPathSafeToFood(const Point* foodPath, int foodPathLen) {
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

  Point vHead = s_vSnakeBuf[0];
  Point vTail = s_vSnakeBuf[vLen - 1];

  return canReach(vHead, vTail, s_vSnakeBuf, vLen, true);
}

// ── Ciclo Hamiltoniano Pré-Computado ────────────────────────────────────────
int getCycleIndex(int x, int y) {
  if (x == 0) return y;
  if (y == 0) return 24 + 23 * (BOARD_SIZE - 1) + (BOARD_SIZE - 1 - x);

  int col = x - 1;
  int colBase = 24 + col * (BOARD_SIZE - 1);

  if (x % 2 == 1) {
    return colBase + (BOARD_SIZE - 1 - y);
  } else {
    return colBase + (y - 1);
  }
}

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

  return direction;
}

bool cellOccupiedExceptTail(int x, int y) {
  for (int i = 0; i < snakeLength - 1; i++) {
    if (snake[i].x == x && snake[i].y == y) return true;
  }
  return false;
}

// ── Flood Fill para área contígua ──────────────────────────────────────────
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

// ── Algoritmo Principal da IA ───────────────────────────────────────────────
bool runAdvancedAI() {
  // Garante que o grid de ocupação está sincronizado com o estado atual da cobra.
  // Defesa contra edge cases (ex: modo reverso) onde snake[] pode ter sido
  // modificado sem um rebuild subsequente.
  rebuildOccupiedGrid();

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
    int distToNeighbor = (neighborIdx - headIdx + N) % N;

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

  // 3. FALLBACK HAMILTONIANO: atalho não encontrou nenhuma célula válida.
  // Antes de usar o Flood Fill cego, tenta seguir o ciclo exato (seguro por definição).
  Direction cycleDir = getNextCycleDirection();
  const int cdx2[4] = { 0, 0, -1, 1 };
  const int cdy2[4] = { -1, 1, 0, 0 };
  int cnx2 = head.x + cdx2[cycleDir];
  int cny2 = head.y + cdy2[cycleDir];

  if (cnx2 >= 0 && cnx2 < BOARD_SIZE && cny2 >= 0 && cny2 < BOARD_SIZE &&
      !cellOccupiedExceptTail(cnx2, cny2)) {
    setDirection(cycleDir);
    return true;
  }

  // 4. Fallback de emergência final: Flood Fill (pode errar em cantos extremos)
  Direction survivalDir = getBestSurvivalMove();
  setDirection(survivalDir);
  return true;
}
