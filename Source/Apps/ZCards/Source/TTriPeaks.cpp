#include "T.h"
#include "../../TriPeaks/Source/TriPeaksGame.cpp"
void TestTriPeaks(void) { TriPeaksGame *g = new TriPeaksGame(); Play("TriPeaks", g, 1000, 100, 52, PILE_STOCK, 5); delete g; }
