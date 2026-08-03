#include "network_manager.h"
#include "web_page.h"
#include "game_logic.h"
#include "ai_bot.h"

#if ENABLE_BACKGROUND_IMAGE
  #include "background.h"
#else
  const char BACKGROUND_BASE64[] PROGMEM = "";
#endif

WebServer server(80);
WebSocketsServer webSocket = WebSocketsServer(81);
bool usingSoftAP = false;

static uint8_t s_fullStateBuf[10 + BOARD_SIZE * BOARD_SIZE * 2];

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
// WEBSOCKET — FUNÇÕES DE BROADCAST BINÁRIO
// ============================================================================

// Helper interno: serializa o estado completo do jogo em s_fullStateBuf.
// Retorna o tamanho do pacote em bytes.
// Elimina a duplicação entre broadcastFullState() e broadcastFullStateTo().
static size_t buildFullStatePacket() {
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

  return bufLen;
}

// Envia o estado completo para TODOS os clientes conectados.
void broadcastFullState() {
  webSocket.broadcastBIN(s_fullStateBuf, buildFullStatePacket());
}

// Envia o estado completo apenas para um cliente específico (ao conectar / re-sync).
void broadcastFullStateTo(uint8_t clientNum) {
  webSocket.sendBIN(clientNum, s_fullStateBuf, buildFullStatePacket());
}

void broadcastDeltaMove(Direction dir) { (void)dir; }
void broadcastDeltaEat(Direction dir)  { (void)dir; }

void broadcastGameEvent(uint8_t evt) {
  if (webSocket.connectedClients() == 0) return;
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
    Serial.printf("🔌 [WS] Cliente #%u conectado\n", num);
    broadcastFullStateTo(num);

  } else if (type == WStype_DISCONNECTED) {
    Serial.printf("🔌 [WS] Cliente #%u desconectado\n", num);

  } else if (type == WStype_TEXT) {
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
// HANDLERS HTTP E INICIALIZAÇÃO
// ============================================================================
void handleRoot() {
  const size_t htmlLen = sizeof(HTML_PAGE) - 1;
  server.setContentLength(htmlLen);
  server.send(200, "text/html", "");
  const size_t CHUNK = 1024;
  for (size_t i = 0; i < htmlLen; i += CHUNK) {
    size_t n = htmlLen - i;
    if (n > CHUNK) n = CHUNK;
    server.sendContent_P(HTML_PAGE + i, n);
    yield();
  }
}

void handleBg() {
  server.send_P(200, "text/plain", BACKGROUND_BASE64);
}

void initNetwork() {
  connectToWiFiOrStartAP();
  WiFi.setSleep(false);

  server.on("/", handleRoot);
  server.on("/bg", handleBg);
  server.begin();

  webSocket.begin();
  webSocket.onEvent(webSocketEvent);
  webSocket.enableHeartbeat(2000, 5000, 1);

  Serial.println("Servidor HTTP e WebSocket iniciados.");
  printAccessLinks();
}
