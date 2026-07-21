const canvas = document.querySelector("#gameCanvas");
const ctx = canvas.getContext("2d");
const scoreEl = document.querySelector("#score");
const bestScoreEl = document.querySelector("#bestScore");
const statusText = document.querySelector("#statusText");
const overlay = document.querySelector("#overlay");
const overlayTitle = document.querySelector("#overlayTitle");
const overlayText = document.querySelector("#overlayText");
const startBtn = document.querySelector("#startBtn");
const pauseBtn = document.querySelector("#pauseBtn");
const restartBtn = document.querySelector("#restartBtn");

const tileCount = 24;
const directions = {
  up: { x: 0, y: -1 },
  down: { x: 0, y: 1 },
  left: { x: -1, y: 0 },
  right: { x: 1, y: 0 },
};

let snake;
let food;
let direction;
let pendingDirection;
let score;
let bestScore = Number(localStorage.getItem("snakeBestScore") || 0);
let running;
let paused;
let gameOver;
let lastStepTime;
let stepDelay;
let touchStart = null;
let animationId = null;

function resizeCanvas() {
  const rect = canvas.getBoundingClientRect();
  const dpr = window.devicePixelRatio || 1;
  const rawSize = Math.round(Math.min(rect.width, rect.height) * dpr);
  const size = Math.max(tileCount * 10, Math.floor(rawSize / tileCount) * tileCount);

  if (canvas.width !== size || canvas.height !== size) {
    canvas.width = size;
    canvas.height = size;
    draw();
  }
}

function cellSize() {
  return canvas.width / tileCount;
}

function resetGame() {
  const center = Math.floor(tileCount / 2);
  snake = [
    { x: center, y: center },
    { x: center - 1, y: center },
    { x: center - 2, y: center },
    { x: center - 3, y: center },
  ];
  direction = directions.right;
  pendingDirection = directions.right;
  score = 0;
  running = false;
  paused = false;
  gameOver = false;
  lastStepTime = 0;
  stepDelay = 120;
  food = spawnFood();
  updateHud("Pegue a fruta e cresca sem bater.");
  setOverlay("Pronto?", "Pressione Espaco ou toque em iniciar.", true);
  draw();
}

function startGame() {
  if (gameOver) {
    resetGame();
  }
  running = true;
  paused = false;
  setOverlay("", "", false);
  updateHud("Boa partida.");
  requestFrame();
}

function togglePause() {
  if (!running || gameOver) {
    return;
  }
  paused = !paused;
  if (paused) {
    setOverlay("Pausado", "Pressione P ou toque em pausar.", true);
    updateHud("Jogo pausado.");
  } else {
    setOverlay("", "", false);
    updateHud("Boa partida.");
    requestFrame();
  }
}

function requestFrame() {
  if (animationId === null) {
    animationId = requestAnimationFrame(loop);
  }
}

function loop(timestamp) {
  animationId = null;
  if (!running || paused || gameOver) {
    return;
  }
  if (timestamp - lastStepTime >= stepDelay) {
    step();
    lastStepTime = timestamp;
  }
  draw();
  requestFrame();
}

function step() {
  direction = pendingDirection;
  const head = snake[0];
  const next = {
    x: head.x + direction.x,
    y: head.y + direction.y,
  };

  if (isWallHit(next) || isSnakeHit(next)) {
    endGame();
    return;
  }

  snake.unshift(next);
  if (next.x === food.x && next.y === food.y) {
    score += 1;
    stepDelay = Math.max(54, 120 - score * 3);
    food = spawnFood();
  } else {
    snake.pop();
  }
  updateHud("Boa partida.");
}

function endGame() {
  running = false;
  gameOver = true;
  bestScore = Math.max(bestScore, score);
  localStorage.setItem("snakeBestScore", String(bestScore));
  updateHud("Fim de jogo.");
  setOverlay("Fim de jogo", "Pressione R ou toque em reiniciar.", true);
  draw();
}

function setDirection(name) {
  const next = directions[name];
  if (!next || gameOver) {
    return;
  }
  if (direction.x + next.x === 0 && direction.y + next.y === 0) {
    return;
  }
  pendingDirection = next;
  if (!running) {
    startGame();
  }
}

function isWallHit(point) {
  return point.x < 0 || point.x >= tileCount || point.y < 0 || point.y >= tileCount;
}

function isSnakeHit(point) {
  const tail = snake[snake.length - 1];
  return snake.some((segment, index) => {
    const isTailMovingAway = index === snake.length - 1 && !(point.x === food.x && point.y === food.y);
    return !isTailMovingAway && segment.x === point.x && segment.y === point.y && segment !== tail;
  });
}

function spawnFood() {
  const empty = [];
  for (let y = 0; y < tileCount; y += 1) {
    for (let x = 0; x < tileCount; x += 1) {
      if (!snake.some((segment) => segment.x === x && segment.y === y)) {
        empty.push({ x, y });
      }
    }
  }
  return empty[Math.floor(Math.random() * empty.length)];
}

function updateHud(message) {
  scoreEl.textContent = score;
  bestScoreEl.textContent = bestScore;
  statusText.textContent = message;
}

function setOverlay(title, text, visible) {
  overlayTitle.textContent = title;
  overlayText.textContent = text;
  overlay.classList.toggle("hidden", !visible);
}

function draw() {
  ctx.clearRect(0, 0, canvas.width, canvas.height);
  drawBoard();
  drawFood();
  drawSnake();
}

function drawBoard() {
  const tile = cellSize();

  ctx.fillStyle = "#151d20";
  ctx.fillRect(0, 0, canvas.width, canvas.height);

  ctx.strokeStyle = "rgba(255, 255, 255, 0.045)";
  ctx.lineWidth = Math.max(1, window.devicePixelRatio || 1);
  for (let i = 0; i <= tileCount; i += 1) {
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
}

function drawFood() {
  const tile = cellSize();
  const x = food.x * tile;
  const y = food.y * tile;
  const cx = x + tile / 2;
  const cy = y + tile / 2;

  ctx.fillStyle = "#ff6b6b";
  ctx.beginPath();
  ctx.arc(cx, cy, tile * 0.34, 0, Math.PI * 2);
  ctx.fill();

  ctx.fillStyle = "#ffd166";
  ctx.beginPath();
  ctx.arc(cx - tile * 0.12, cy - tile * 0.16, tile * 0.09, 0, Math.PI * 2);
  ctx.fill();
}

function drawSnake() {
  const tile = cellSize();

  snake.forEach((segment, index) => {
    const x = segment.x * tile;
    const y = segment.y * tile;
    const inset = index === 0 ? tile * 0.08 : tile * 0.12;
    ctx.fillStyle = index === 0 ? "#60d394" : "#3dbb74";
    roundedRect(x + inset, y + inset, tile - inset * 2, tile - inset * 2, tile * 0.25);
    ctx.fill();

    if (index === 0) {
      drawEyes(x, y, tile);
    }
  });
}

function drawEyes(x, y, tile) {
  const eyeOffset = tile * 0.25;
  const eyeRadius = tile * 0.11;
  const centerX = x + tile / 2;
  const centerY = y + tile / 2;
  const lookX = direction.x * tile * 0.12;
  const lookY = direction.y * tile * 0.12;

  ctx.fillStyle = "#0e1517";
  ctx.beginPath();
  ctx.arc(centerX - eyeOffset + lookX, centerY - eyeOffset + lookY, eyeRadius, 0, Math.PI * 2);
  ctx.arc(centerX + eyeOffset + lookX, centerY - eyeOffset + lookY, eyeRadius, 0, Math.PI * 2);
  ctx.fill();
}

function roundedRect(x, y, width, height, radius) {
  ctx.beginPath();
  ctx.moveTo(x + radius, y);
  ctx.arcTo(x + width, y, x + width, y + height, radius);
  ctx.arcTo(x + width, y + height, x, y + height, radius);
  ctx.arcTo(x, y + height, x, y, radius);
  ctx.arcTo(x, y, x + width, y, radius);
  ctx.closePath();
}

function handleKey(event) {
  const keyMap = {
    ArrowUp: "up",
    w: "up",
    W: "up",
    ArrowDown: "down",
    s: "down",
    S: "down",
    ArrowLeft: "left",
    a: "left",
    A: "left",
    ArrowRight: "right",
    d: "right",
    D: "right",
  };

  if (keyMap[event.key]) {
    event.preventDefault();
    setDirection(keyMap[event.key]);
  } else if (event.key === " " || event.key === "Enter") {
    event.preventDefault();
    startGame();
  } else if (event.key === "p" || event.key === "P") {
    togglePause();
  } else if (event.key === "r" || event.key === "R") {
    resetGame();
    startGame();
  }
}

function handleTouchStart(event) {
  const touch = event.changedTouches[0];
  touchStart = { x: touch.clientX, y: touch.clientY };
}

function handleTouchEnd(event) {
  if (!touchStart) {
    return;
  }
  const touch = event.changedTouches[0];
  const dx = touch.clientX - touchStart.x;
  const dy = touch.clientY - touchStart.y;
  touchStart = null;
  if (Math.max(Math.abs(dx), Math.abs(dy)) < 24) {
    return;
  }
  if (Math.abs(dx) > Math.abs(dy)) {
    setDirection(dx > 0 ? "right" : "left");
  } else {
    setDirection(dy > 0 ? "down" : "up");
  }
}

startBtn.addEventListener("click", startGame);
pauseBtn.addEventListener("click", togglePause);
restartBtn.addEventListener("click", () => {
  resetGame();
  startGame();
});
document.addEventListener("keydown", handleKey);
document.querySelectorAll("[data-dir]").forEach((button) => {
  button.addEventListener("click", () => setDirection(button.dataset.dir));
});
canvas.addEventListener("touchstart", handleTouchStart, { passive: true });
canvas.addEventListener("touchend", handleTouchEnd, { passive: true });
window.addEventListener("resize", resizeCanvas);

resetGame();
resizeCanvas();
