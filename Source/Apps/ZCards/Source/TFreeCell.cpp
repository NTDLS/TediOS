#include "T.h"
#include "../../FreeCell/Source/FreeCell.cpp"

void TestFreeCell(void) { FreeCell *g = new FreeCell(); g->Deal(1); static const char r[] = "A23456789TJQK", s[] = "SHDC"; char a[40] = "";
 for(int c = 0; c < 8; c++) { const int x = g->Card(PILE_COLUMN + c, 0); snprintf(a + strlen(a), 4, "%c%c ", r[CARD_RANK(x)], s[CARD_SUIT(x)]); }
 Say("FreeCell 1: %s\n", a); if(strcmp(a, "JD 2D 9H JC 5D 7H 7C 5H ")) { gBad++; Say("BAD deal\n"); }
 if(g->MostCards(PILE_COLUMN) != 5) { gBad++; Say("BAD most\n"); }
 Play("FreeCell", g, 100, 400, 52, 0, 0); delete g; }
