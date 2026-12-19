
#include "T.h"
#include "../../../Common/Program/API.h"
char gOut[9000]; int gBad;
static SNAP gA, gB;
void Take(CardGame *g, SNAP *s) { memset(s, 0, sizeof(*s)); for(int p = 0; p < g->Piles(); p++) { s->n[p] = g->Count(p); for(int i = 0; i < g->Count(p); i++) { s->c[p][i] = g->Card(p, i); if(!g->IsFaceUp(p, i)) s->h[p]++; } } s->score = g->Score(); s->moves = g->Moves(); }
static void Bad(const char *n, const char *w) { if(gBad++ < 10) Say("BAD %s %s\n", n, w); }
static void Tally(const SNAP *s, int *t) { memset(t, 0, 52 * sizeof(int)); for(int p = 0; p < CARDGAME_MAX_PILES; p++) for(int i = 0; i < s->n[p]; i++) t[s->c[p][i]]++; }
void Play(const char *sName, CardGame *g, int iGames, int iMaxMoves, int iCards, int iClickPile, int iClickChance)
{
	const uint t0 = GetTickCount(); int won = 0, lost = 0, moves = 0; Random D(7); int t1[52], t2[52];
	for(int n = 1; n <= iGames; n++)
	{
		g->Deal(n); Take(g, &gA); int c = 0; for(int p = 0; p < 32; p++) c += gA.n[p]; if(c != iCards) Bad(sName, "count"); Tally(&gA, t1);
		if(g->CanUndo()) Bad(sName, "undo at start");
		for(int m = 0; m < iMaxMoves && !g->IsWon(); m++)
		{
			Take(g, &gA); bool done = false;
			for(int p = 0; p < g->Piles() && !done; p++) done = p != iClickPile && g->CanClick(p) && D.Chance(90) && g->Click(p);
			for(int p = 0; p < g->Piles() && !done; p++) done = D.Chance(70) && g->MoveUp(p);
			if(!done && !D.Chance(iClickChance)) { int f = 0, bf = 0, bi = 0, bt = 0;
				for(int a = 0; a < g->Piles(); a++) for(int i = 0; i < g->Count(a); i++) if(g->CanTake(a, i)) for(int b = 0; b < g->Piles(); b++) if(a != b && g->CanMove(a, i, b) && D.Range(0, f++) == 0) { bf = a; bi = i; bt = b; }
				if(f) { done = g->Move(bf, bi, bt); if(!done) Bad(sName, "move refused"); } }
			if(!done) done = g->Click(iClickPile);
			if(!done) { if(g->IsLost()) { lost++; break; } continue; }
			moves++; while(g->Step()) { }
			Take(g, &gB); Tally(&gB, t2); if(memcmp(t1, t2, sizeof(t1))) Bad(sName, "cards changed");
			for(int p = 0; p < g->Piles(); p++) if(g->Count(p) && p != iClickPile && !g->IsFaceUp(p, g->Count(p) - 1) && g->CanTake(p, g->Count(p) - 1)) Bad(sName, "takes hidden");
			if(D.Chance(10)) { if(!g->Undo()) Bad(sName, "no undo"); Take(g, &gB); if(memcmp(&gA, &gB, sizeof(gA))) Bad(sName, "undo"); }
		}
		won += g->IsWon();
		while(g->CanUndo()) g->Undo(); g->Moves() == 0 || g->Moves() > 100 ? (void)0 : Bad(sName, "undo to start");
	}
	Say("%s: %d games, %d won, %d lost, %d moves, %d ms\n", sName, iGames, won, lost, moves, GetTickCount() - t0);
}
void TestKlondike(void); void TestFreeCell(void); void TestCruel(void); void TestSpider(void); void TestTriPeaks(void); void TestTut(void);
extern "C" int ProgramMain(void)
{
	TestKlondike(); TestFreeCell(); TestCruel(); TestSpider(); TestTriPeaks(); TestTut();
	Say("%d bad\n", gBad);
	{ File F("C:\\ZCARDS.TXT", FILE_WRITE | FILE_CREATE | FILE_TRUNCATE); F.Write(gOut, strlen(gOut)); }
	return 0;
}
