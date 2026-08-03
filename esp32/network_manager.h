#ifndef NETWORK_MANAGER_H
#define NETWORK_MANAGER_H

#include "config.h"
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>

extern WebServer server;
extern WebSocketsServer webSocket;
extern bool usingSoftAP;

void startSoftAP();
void connectToWiFiOrStartAP();
void printAccessLinks();

void broadcastFullState();
void broadcastFullStateTo(uint8_t clientNum);
void broadcastDeltaMove(Direction dir);
void broadcastDeltaEat(Direction dir);
void broadcastGameEvent(uint8_t evt);

void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length);
void handleRoot();
void handleBg();
void initNetwork();

#endif // NETWORK_MANAGER_H
