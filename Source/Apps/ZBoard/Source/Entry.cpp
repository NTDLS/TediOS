#pragma GCC optimize ("O2")
#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../Chess/Source/ChessBoard.h"
#include "../../Blackjack/Source/BlackjackGame.h"
#include "../../LifeGenesis/Source/LifePlayer.h"
#include "../../RattlerRace/Source/RattlerGame.h"
static char gOut[9000];
#define Say(...) snprintf(gOut + strlen(gOut), 500, __VA_ARGS__)
static void Save(void) { File F("C:\\ZBOARD.TXT", FILE_WRITE | FILE_CREATE | FILE_TRUNCATE); F.Write(gOut, strlen(gOut)); }
static int Perft(ChessBoard *b, int d) { MOVE m[CHESS_MAX_MOVES]; int c = b->PossibleMoves(m, false), n = 0; for(int i = 0; i < c; i++) if(b->MakeMove(m[i])) { n += (d > 1) ? Perft(b, d - 1) : 1; b->TakeBack(); } return n; }
static void Put(LifeGrid *g, int x, int y, const char *s, uint c) { for(int sx = x; *s; s++) if(*s == '/') { y++; x = sx; } else { if(*s == 'O') g->SetCell(x, y, c); x++; } }
static bool LifePlay(int a, int b, int *w) { LifeGrid *g = new LifeGrid(); LifePlayer p; Random D; g->SetSize(24, 15); for(int i = 0; i < 180; i++) if(D.Chance(32)) { uint c = D.Chance(50) ? LIFE_BLUE : LIFE_RED; g->SetCell(i % 24, i / 24, c); g->SetCell(23 - i % 24, 14 - i / 24, LIFE_OTHER(c)); }
	int t = 0; for(; t < 400 && g->Count(LIFE_BLUE) && g->Count(LIFE_RED); t++) { LIFETURN T, U; p.Choose(*g, LIFE_BLUE, a, &T); LifeGrid O(*g); p.Apply(g, LIFE_BLUE, &T); p.Choose(p.SeesTurn(b) ? *g : O, LIFE_RED, b, &U); p.Apply(g, LIFE_RED, &U); g->Next(); } w[0] += g->Count(LIFE_BLUE) && !g->Count(LIFE_RED); w[1] += !g->Count(LIFE_BLUE) && g->Count(LIFE_RED); w[2] += t; delete g; return true; }
//Finds a way for the player to a target
static bool Way(RattlerGame *g, SNAKECELL *out, bool door) { static short q[988]; static byte f[988]; memset(f, 0, sizeof(f)); for(int i = 0; i < 988; i++) if(g->IsWall(i % 38, i / 38)) f[i] = 255;
	for(int s = 0; s < g->Snakes(); s++) if(g->Snake(s)->bAlive) for(int c = 0; c < g->Snake(s)->iLength; c++) f[g->Snake(s)->Cells[c].iY * 38 + g->Snake(s)->Cells[c].iX] = 255;
	for(int b = 0; b < g->Balls(); b++) for(int dy = -1; dy < 2; dy++) for(int dx = -1; dx < 2; dx++) f[(g->Ball(b)->Cell.iY + dy) * 38 + g->Ball(b)->Cell.iX + dx] = 255;
	static const SNAKECELL d[4] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } }; int a = 0, e = 0; q[e++] = g->Snake(0)->Cells[0].iY * 38 + g->Snake(0)->Cells[0].iX; SNAKECELL any = g->Snake(0)->Going;
	while(a < e) { int c = q[a++]; bool hit = door ? c == 18 : false; for(int i = 0; i < 4 && !door; i++) hit = hit || (g->Apple(i)->uKind && g->Apple(i)->Cell.iY * 38 + g->Apple(i)->Cell.iX == c); if(hit && a > 1) { *out = d[f[c] - 1]; return true; }
		for(int t = 0; t < 4; t++) { int n = c + d[t].iY * 38 + d[t].iX; if(n < 0 || n >= 988 || f[n]) continue; f[n] = a == 1 ? t + 1 : f[c]; if(a == 1) any = d[t]; q[e++] = n; } } *out = any; return false; }
extern "C" int ProgramMain(void)
{
	ChessBoard *b = new ChessBoard(); int n = Perft(b, 5); Say("perft 0 %s, ", n == 4865609 ? "ok" : "BAD"); b->SetPosition("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"); n = Perft(b, 4); Say("perft 1 %s\n", n == 4085603 ? "ok" : "BAD"); delete b;
	Save();
	LifeGrid *g = new LifeGrid(); Put(g, 1, 1, ".O/..O/OOO", LIFE_BLUE); for(int i = 0; i < 40; i++) g->Next(); Say("glider %s ", g->Count(LIFE_BLUE) == 5 && g->Cell(12, 11) && g->Cell(13, 12) ? "ok" : "BAD");
	g->SetSize(64, 40); Put(g, 1, 1, "........................O/......................O.O/............OO......OO............OO/...........O...O....OO............OO/OO........O.....O...OO/OO........O...O.OO....O.O/..........O.....O.......O/...........O...O/............OO", LIFE_RED); n = g->Count(LIFE_RED); for(int i = 0; i < 60; i++) g->Next(); Say("gun %s ", n == 36 && g->Count(LIFE_RED) == 46 ? "ok" : "BAD");
	g->SetSize(64, 40); Put(g, 10, 10, "OO.", LIFE_RED); Put(g, 12, 10, "O", LIFE_BLUE); g->Next(); Say("majority %s\n", g->Cell(11, 9) == LIFE_RED && g->Cell(11, 10) == LIFE_RED && g->Count(LIFE_BLUE) == 0 ? "ok" : "BAD"); delete g;
	for(int lv = 0; lv < 3; lv++) { int w[3] = { 0, 0, 0 }; uint t = GetTickCount(); for(int i = 0; i < 40; i++) LifePlay(1, lv, w); Say("life player 1 against %d: %d won %d lost, %d turns, %d ms\n", lv, w[0], w[1], w[2], GetTickCount() - t); Save(); }
	RattlerGame *r = new RattlerGame();
	for(int sn = 3; sn < 4; sn++) { int done = 0, died = 0, steps = 0, bad = 0, score = 0; uint t = GetTickCount(); r->ClearScore();
		r->SetUp(sn, sn, sn); for(int room = 1; room <= 30; room++) { bool ok = false; for(int life = 0; life < 6 && !ok; life++) { r->StartRoom(room, life > 0); int s = 0; uint res = RATTLER_PLAYING;
			for(; s < 6000 && res == RATTLER_PLAYING; s++) { SNAKECELL w; if(r->Snake(0)->iLength > 1 || s > 0) { Way(r, &w, r->IsOpen()); r->Turn(w.iX, w.iY); } res = r->Step(); r->AddTime(0.1f); steps++;
				for(int a = 0; a < 4; a++) if(r->Apple(a)->uKind && r->IsWall(r->Apple(a)->Cell.iX, r->Apple(a)->Cell.iY)) bad++; for(int q = 0; q < r->Balls(); q++) if(r->IsWall(r->Ball(q)->Cell.iX, r->Ball(q)->Cell.iY)) bad++; }
			if(res == RATTLER_LEFT) ok = true; else if(res == RATTLER_DIED) died++; else { bad++; Say("room %d never ends\n", room); } } if(ok) done++; else Say("room %d not done\n", room); }
		Say("rattler %d snakes: %d of 30 rooms, %d lives lost, %d steps, score %d, bad %d, %d ms\n", sn, done, died, steps, r->Score(), bad, GetTickCount() - t); Save(); }
	Say("END\n"); Save(); return 0;
}
