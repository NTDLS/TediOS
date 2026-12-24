# Cards

What card games for one player have in common: the rules, the table and the window. Solitaire, FreeCell, Cruel, Spider, TriPeaks and Tut's Tomb are
made with it. A game says where its piles are and which moves are right. Dragging, clicking, undo, the numbers of the games and the statistics come with the library.

Name `Forms Imaging Game Cards` in the `Build.bat`, and include `Cards/Cards.h`.

| Class | What it is |
|---|---|
| `CardGame` | The rules, without any drawing |
| `CardTable` | The control with the cards |
| `CardForm` | The window with the menus, the score and the statistics |

`Source\Apps\Cruel` is the shortest example.

## CardGame

The cards are in piles, numbered from 0. A card is a number from 0 to 51: `CARD_SUIT()`, `CARD_RANK()` and `CARD_RED()` take it apart. Derive from it and write these:

| Virtual | What it does |
|---|---|
| `SetUp(uSeed)` | Puts the cards on the empty piles. `Shuffle(uSeed, pDeck)` mixes a deck, `Put(iPile, iCard)` puts a card on a pile, `Hide(iPile, iCards)` turns the ones at the bottom over |
| `CanTake(iPile, iIndex)` | May this card be taken, with those on top of it? |
| `CanMove(iFrom, iIndex, iTo)` | May they go there? |
| `IsWon()`, `IsLost()` | `IsLost()` is not needed |
| `DoMove(iFrom, iIndex, iTo)` | Makes the move. By itself, it moves the cards |
| `CanClick(iPile)`, `DoClick(iPile)` | For a pile that does something, like the stock |
| `MoveUp(iPile)` | For a double click: the card on top, to where it belongs |
| `FindStep(&iFrom, &iTo)` | A move that the game makes itself |

`Undo()` takes back everything in the table, up to `CARDGAME_MAX_UNDO` (1000) moves: the cards, `iScore`, and `iExtra` for what else a game has to remember.
There can be `CARDGAME_MAX_PILES` (32) piles with `CARDGAME_MAX_CARDS` (104) cards each.

A test needs no window: `Deal()`, `Move()`, `Click()` and `Undo()` do all that the mouse does.

## CardTable

| Member | What it does |
|---|---|
| `SetPlace(iPile, iX, iY, iEmptyFrame)` | Where a pile is, and what is seen when it is empty, like `FRAME_EMPTY` |
| `SetColumn(iPile, iBottom)` | The cards go down, and get closer when they would go below `iBottom` |
| `SetFan(iPile)` | The last three cards are next to each other |
| `SetGoal(iPile)` | Its cards jump off the table after a win |

A card has `CARD_WIDTH` (80) * `CARD_HEIGHT` (112) pixels. The pictures are in `AppData\<game>\Cards.png`, each game has its own file. The 52 cards come
first, from the ace to the king of spades, hearts, diamonds and clubs, then the back and the empty places.

## CardForm

Takes a `CARDFORM` with the name, the title, the help, the size of the table and the options of the game, like one or three cards at a time. `Run()` is the whole application. The number after the name of the
application is the number of the game.
