////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CARDS_CARDFORM_H_
#define _CARDS_CARDFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CardForm: the window of a card game for one player. It has the menus, a number for each game, the score, the time and the
        statistics. A game derives from it, puts the piles on this->Table, and has the rest in a CARDFORM:

            class CruelForm : public CardForm {
            public:
                CruelForm(void) : CardForm(&gCruel, &this->Rules) { ... }
            private:
                Cruel Rules;
            };
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "CardTable.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CARDFORM_MAX_OPTIONS	4
#define CARDFORM_MAX_NUMBER		999999

//One way to play the game, like with one or three cards at a time.
typedef struct _tag_CardOption {
	const char *sMenu;
	int iValue;
	const char *sPrefix;			//Of its statistics in Settings.yaml, "" if all have the same.
} CARDOPTION;

typedef struct _tag_CardFormInfo {
	const char *sName;				//Of the directory in AppData.
	const char *sTitle;
	const char *sHelp;				//How to play.
	int iWidth;						//Of the table.
	int iHeight;
	const char *sOption;			//The name of the option in Settings.yaml, NULL if there are none.
	const CARDOPTION *pOptions;		//The first one is the default.
	int iOptions;
	const char *sClick;				//For the menu: what a click on iClickPile does. NULL for none.
	int iClickPile;
	bool bMoveUp;					//It has foundations, for "All to the foundations".
} CARDFORM;

class CardForm : public Form {
public:
	CardForm(const CARDFORM *pInfo, CardGame *pRules);	//The rules may not be ready yet, they are used by Run().

	int Run(void);					//The whole application, with the number of the game from the arguments.

protected:
	virtual void OnOption(int iValue) { }	//Before the cards are dealt.
	virtual void StatusText(char *sOut, uint uSize);	//The line at the bottom, while a game is played.

	CardTable Table;
	ContextMenu *pHelpMenu;			//For what the game adds, like its About.

private:
	void StartGame(int iNumber);
	void ShowTime(void);
	const char *Key(const char *sName);		//The name of a statistic, for the current option.
	int AnyNumber(void) { return this->Dice.Range(1, CARDFORM_MAX_NUMBER); }

	void OnChanged(Component *pSender);
	void OnWon(Component *pSender);
	void OnClock(Component *pSender) { this->ShowTime(); }
	void OnNew(Component *pSender) { this->StartGame(this->AnyNumber()); }
	void OnAgain(Component *pSender) { this->StartGame(this->iNumber); }
	void OnNumber(Component *pSender);
	void OnChooseOption(Component *pSender);
	void OnStatistics(Component *pSender);
	void OnExit(Component *pSender) { this->Close(); }
	void OnMoveOpening(Component *pSender);
	void OnUndo(Component *pSender) { this->Table.Undo(); }
	void OnClickPile(Component *pSender) { this->Table.ClickPile(this->pInfo->iClickPile); }
	void OnMoveUp(Component *pSender) { this->Table.MoveAllUp(); }
	void OnHelp(Component *pSender) { MessageBox::Show(this, this->pInfo->sHelp, "How to play"); }

	const CARDFORM *pInfo;
	CardGame *pRules;
	MainMenu Bar;
	StatusBar Status;
	Timer Clock;
	MenuItem *pOptionItems[CARDFORM_MAX_OPTIONS];
	MenuItem *pUndo;
	MenuItem *pClick;
	int iScorePanel;
	int iTimePanel;
	int iNumber;					//Of this game.
	int iOption;					//The index.
	bool bCounted;					//This game is in the statistics.
	char sKey[APPSETTINGS_NAME_SIZE];
	AppSettings Saved;
	Random Dice;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
