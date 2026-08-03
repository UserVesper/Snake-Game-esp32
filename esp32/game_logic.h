#ifndef GAME_LOGIC_H
#define GAME_LOGIC_H

#include "config.h"

extern Point snake[MAX_SNAKE_LENGTH];
extern Point food;
extern int snakeLength;
extern int score;
extern int bestScore;
extern unsigned long stepSpeedMs;

extern Direction direction;
extern Direction pendingDirection;

extern bool gameRunning;
extern bool gamePaused;
extern bool gameOver;
extern bool gameWon;
extern bool reverseMode;

extern unsigned long lastStepMs;
extern unsigned long lastPeriodicSyncMs;

bool samePoint(Point a, Point b);
bool isOpposite(Direction current, Direction next);
bool cellHasSnake(int x, int y);   // O(1) — usa o grid de ocupação interno
void rebuildOccupiedGrid();        // Reconstrói o grid após mudanças na cobra


void winGame();
void spawnFood();
void resetGame();
void startGame();
void pauseGame();
void setDirection(Direction next);
unsigned long currentStepMs();
void finishGame();
bool hitSelf(Point next, bool ateFood);
void updateGame();

#endif // GAME_LOGIC_H
