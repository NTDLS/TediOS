#include "T.h"
#include "../../Cruel/Source/Cruel.cpp"
void TestCruel(void) { Cruel *g = new Cruel(); Play("Cruel", g, 200, 600, 52, PILE_DEAL, 3); delete g; }
