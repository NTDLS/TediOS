#include "T.h"
#include "../../Spider/Source/SpiderGame.cpp"
void TestSpider(void) { SpiderGame *g = new SpiderGame(); for(int s = 1; s <= 4; s *= 2) { g->SetSuits(s); char n[16]; snprintf(n, 16, "Spider %d", s); Play(n, g, 20, 500, 104, PILE_STOCK, 3); } delete g; }
