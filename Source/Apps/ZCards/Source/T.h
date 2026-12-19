
#ifndef T_H
#define T_H
#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Cards/CardGame.h"
extern char gOut[9000];
#define Say(...) snprintf(gOut + strlen(gOut), 400, __VA_ARGS__)
extern int gBad;
typedef struct { byte c[CARDGAME_MAX_PILES][CARDGAME_MAX_CARDS]; byte n[CARDGAME_MAX_PILES], h[CARDGAME_MAX_PILES]; int score, moves; } SNAP;
void Take(CardGame *g, SNAP *s);
//Prefers moves up, then clicks for the stock less often
void Play(const char *sName, CardGame *g, int iGames, int iMaxMoves, int iCards, int iClickPile, int iClickChance);
#endif
