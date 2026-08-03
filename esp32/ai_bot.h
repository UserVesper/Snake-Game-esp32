#ifndef AI_BOT_H
#define AI_BOT_H

#include "config.h"

extern bool aiMode;
extern unsigned long s_aiStartMs;

bool aiTimedOut();
bool canReach(Point start, Point target, const Point* body, int bodyLen, bool treatTailAsWalkable);
bool findPathAStar(Point start, Point target, const Point* body, int bodyLen, bool treatTailAsWalkable, Point* outPath, int &outPathLen);
bool isPathSafeToFood(const Point* foodPath, int foodPathLen);
int getCycleIndex(int x, int y);
Direction getNextCycleDirection();
bool cellOccupiedExceptTail(int x, int y);
int computeFloodFill(int startX, int startY);
Direction getBestSurvivalMove();
bool runAdvancedAI();

#endif // AI_BOT_H
