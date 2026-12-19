#include "T.h"
#include "../../Solitaire/Source/Klondike.cpp"
void TestKlondike(void) { Klondike *g = new Klondike(); Play("Klondike 1", g, 100, 500, 52, PILE_STOCK, 30); g->SetDrawCount(3); Play("Klondike 3", g, 60, 500, 52, PILE_STOCK, 30); delete g; }
