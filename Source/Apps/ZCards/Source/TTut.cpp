#include "T.h"
#include "../../TutsTomb/Source/PyramidGame.cpp"
void TestTut(void) { PyramidGame *g = new PyramidGame(); Play("Tut 1", g, 500, 100, 52, PILE_STOCK, 10); g->SetDrawCount(3); Play("Tut 3", g, 300, 200, 52, PILE_STOCK, 10); delete g; }
