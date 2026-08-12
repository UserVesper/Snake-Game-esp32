#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>

#include "config.h"
#include "led_control.h"
#include "buttons.h"
#include "game_logic.h"
#include "ai_bot.h"
#include "network_manager.h"

// ============================================================================
// SETUP DA PLACA (ARDUINO / ESP32-C3)
// ============================================================================
void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0); // Evita travamento na Serial CDC Nativa do ESP32-C3
  unsigned long startSerial = millis();
  while (!Serial && millis() - startSerial < 1500) { delay(10); }

  Serial.println("\n--- Iniciando Snake para ESP32-C3 (Arquitetura Modularizada) ---");

  initButtons();
  initLed();
  initNetwork();
  resetGame();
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
  yield(); // Cede CPU ao RTOS/WiFi stack sem bloqueio

  // Re-sync de segurança (Fallback)
  unsigned long now = millis();
  if (gameRunning && webSocket.connectedClients() > 0) {
    if (now - lastPeriodicSyncMs >= 2000) {
      lastPeriodicSyncMs = now;
      broadcastFullState();
    }
  }

  // Log periódico de memória (a cada 3 segundos) — apenas em DEBUG
#if DEBUG
  static unsigned long lastHeapLogMs = 0;
  if (now - lastHeapLogMs >= 3000) {
    lastHeapLogMs = now;
    uint32_t freeHeap  = ESP.getFreeHeap();
    uint32_t totalHeap = ESP.getHeapSize();
    uint32_t usedHeap  = totalHeap - freeHeap;
    float usedPct = (float)usedHeap / totalHeap * 100.0f;

    Serial.printf("[MEMORIA] Usada: %u KB / %u KB (%.1f%%) | Livre: %u KB | Min: %u KB\n",
                  usedHeap / 1024, totalHeap / 1024, usedPct,
                  freeHeap / 1024, ESP.getMinFreeHeap() / 1024);
  }
#endif
}
