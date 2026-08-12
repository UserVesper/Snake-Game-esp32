#ifndef WEB_PAGE_H
#define WEB_PAGE_H

#include <Arduino.h>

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
    #wsStatus { color: #ef4444; transition: color 0.4s; }
    #wsStatus.connected { color: #22c55e; }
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
        <span id="wsStatus" title="WebSocket" style="font-size:1.3rem; line-height:1; cursor:default;">&#9679;</span>
      </div>
    </div>
    <div class="board-wrapper">
      <div class="board-container">
        <canvas id="canvas" width="480" height="480"></canvas>
        <div id="overlay" class="overlay hidden">
          <h2 id="ovTitle"></h2>
          <p id="ovSub"></p>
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

      ws.onopen  = () => {
        console.log('[WS] Conectado');
        const dot = document.getElementById('wsStatus');
        if (dot) dot.classList.add('connected');
        requestSync();
      };
      ws.onclose = () => {
        console.log('[WS] Desconectado. Reconectando em 1s...');
        const dot = document.getElementById('wsStatus');
        if (dot) dot.classList.remove('connected');
        setTimeout(initWebSocket, 1000);
      };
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
          } else if (type === MSG_GAME_EVENT) {
            parseGameEvent(view);
          }
        } catch (err) {
          console.error('[WS Error] Falha ao processar mensagem, solicitando sync:', err);
          requestSync();
        }
      };
    }

    // Chamado quando a cobra come: dispara flash visual no local da comida
    let eatFlash = 0;         // frames restantes do flash
    let eatFlashPos = { x: 0, y: 0 }; // posição da comida no momento de comer
    function onEat() {
      eatFlashPos = { x: food.x, y: food.y };
      eatFlash = 10; // ~167ms a 60fps
    }

    // Detecta quando comeu comparando o score anterior
    let lastScore = 0;
    function checkEatFlash() {
      if (score > lastScore) { onEat(); }
      lastScore = score;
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
      checkEatFlash(); // verifica se comeu e dispara flash
      needsRedraw = true;
    }


    // MSG_GAME_EVENT: [0x04][event][score_lo][score_hi]
    function parseGameEvent(view) {
      if (view.byteLength < 4) return;
      const evt = view.getUint8(1);
      score = view.getUint8(2) | (view.getUint8(3) << 8);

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

        // ── FLASH DE "COMEU" (ring expandindo) ────────────────────────────────
        if (eatFlash > 0) {
          const progress = 1 - eatFlash / 10;  // 0 → 1
          const radius   = CS * (0.4 + progress * 0.9);
          const alpha    = eatFlash / 10;
          ctx.save();
          ctx.strokeStyle = `rgba(250, 204, 21, ${alpha})`;
          ctx.lineWidth   = 2;
          ctx.beginPath();
          ctx.arc((eatFlashPos.x + 0.5) * CS, (eatFlashPos.y + 0.5) * CS, radius, 0, Math.PI * 2);
          ctx.stroke();
          ctx.restore();
          eatFlash--;
          needsRedraw = true;
        }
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

      ctx.restore(); // Restaura o contexto após a cabeça rotacionada

      // ── FLASH DE "COMEU" (modo normal) — fora do save/restore da cabeça ──
      if (eatFlash > 0) {
        const progress = 1 - eatFlash / 10;
        const radius   = CS * (0.4 + progress * 0.9);
        const alpha    = eatFlash / 10;
        ctx.save();
        ctx.strokeStyle = `rgba(250, 204, 21, ${alpha})`;
        ctx.lineWidth   = 3;
        ctx.shadowColor = 'rgba(250, 204, 21, 0.6)';
        ctx.shadowBlur  = 8;
        ctx.beginPath();
        ctx.arc((eatFlashPos.x + 0.5) * CS, (eatFlashPos.y + 0.5) * CS, radius, 0, Math.PI * 2);
        ctx.stroke();
        ctx.restore();
        eatFlash--;
        needsRedraw = true;
      }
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

    // ── SWIPE TOUCH NO CANVAS (gesture mobile) ──────────────────────────
    let swipeX = 0, swipeY = 0;
    canvas.addEventListener('touchstart', (e) => {
      swipeX = e.touches[0].clientX;
      swipeY = e.touches[0].clientY;
    }, { passive: true });
    canvas.addEventListener('touchend', (e) => {
      const dx = e.changedTouches[0].clientX - swipeX;
      const dy = e.changedTouches[0].clientY - swipeY;
      if (Math.abs(dx) < 20 && Math.abs(dy) < 20) return; // tap curto: ignora
      if (Math.abs(dx) > Math.abs(dy)) {
        sendDir(dx > 0 ? 'right' : 'left');
      } else {
        sendDir(dy > 0 ? 'down' : 'up');
      }
    }, { passive: true });

    requestAnimationFrame(animLoop);
  </script>
</body>
</html>
)rawliteral";

#endif // WEB_PAGE_H
