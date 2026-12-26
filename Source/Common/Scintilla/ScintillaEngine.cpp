////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCINTILLA_SCINTILLAENGINE_CPP_
#define _SCINTILLA_SCINTILLAENGINE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ScintillaEngine: the editor of Scintilla, with the keys, the mouse, the clipboard, the timers and the scroll bars of TediOS.
    Everything that comes from the control goes through Guard(): no exception leaves it, and the control raises its events when Scintilla is done, not in the
        middle of a change.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ScintillaPlatform.h"

#include "CharacterCategoryMap.h"
#include "Position.h"
#include "UniqueString.h"
#include "SplitVector.h"
#include "Partitioning.h"
#include "RunStyles.h"
#include "ContractionState.h"
#include "CellBuffer.h"
#include "CallTip.h"
#include "KeyMap.h"
#include "Indicator.h"
#include "LineMarker.h"
#include "Style.h"
#include "ViewStyle.h"
#include "CharClassify.h"
#include "Decoration.h"
#include "CaseFolder.h"
#include "CaseConvert.h"
#include "Document.h"
#include "Selection.h"
#include "PositionCache.h"
#include "EditModel.h"
#include "MarginView.h"
#include "EditView.h"
#include "Editor.h"
#include "AutoComplete.h"
#include "ScintillaBase.h"
#include "Lexilla.h"
#include "LexerModule.h"

using Scintilla::Message;
using Scintilla::KeyMod;
using Scintilla::Keys;

extern const Lexilla::LexerModule gLexGas;	//LexGas.cpp

#define TICK_REASONS		5		//Of Editor::TickReason.
#define SCROLL_MARGIN		20		//The least room at the right of the longest line.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//How the text that was copied last goes back in. The clipboard of TediOS only has the text itself.
static uint guOwnChange;
static bool gbRectangular;
static bool gbLines;

class ScintillaEngine final : public EditorEngine, private SI::ScintillaBase {
public:
	explicit ScintillaEngine(EditorHost *pHost);
	~ScintillaEngine(void) override;

	long Send(uint uMessage, size_t uFirst, long iSecond) override;
	bool SetLexer(const char *sName) override;
	void Paint(Painter *pPainter, const Rect &rClip) override;
	void PaintTip(Painter *pPainter) override;
	void Resized(void) override;
	void SetFocused(bool bFocused) override;
	bool Key(const KEYPRESS *pKey) override;
	void Mouse(MOUSEACTION Action, int iX, int iY, uint uModifiers) override;
	void ClickTip(int iX, int iY) override;
	void ListChanged(bool bActivated) override;
	void ScrollToLine(int iLine) override;

private:
	//Of Scintilla:
	Scintilla::sptr_t WndProc(Message iMessage, Scintilla::uptr_t wParam, Scintilla::sptr_t lParam) override;
	Scintilla::sptr_t DefWndProc(Message iMessage, Scintilla::uptr_t wParam, Scintilla::sptr_t lParam) override { return 0; }
	void SetVerticalScrollPos(void) override { this->pHost->MoveBars((int)this->topLine, this->xOffset); }
	void SetHorizontalScrollPos(void) override { this->pHost->MoveBars((int)this->topLine, this->xOffset); }
	bool ModifyScrollBars(Sci::Line nMax, Sci::Line nPage) override;
	void Copy(void) override;
	bool CanPaste(void) override { return SI::Editor::CanPaste() && Clipboard::HasText(); }
	void Paste(void) override;
	void CopyToClipboard(const SI::SelectionText &selectedText) override;
	void ClaimSelection(void) override { }
	void NotifyChange(void) override { }
	void NotifyParent(Scintilla::NotificationData scn) override;
	void SetMouseCapture(bool on) override { this->bCaptured = on; }	//The form sends the mouse to the control as long as a button is down.
	bool HaveMouseCapture(void) override { return this->bCaptured; }
	void StartDrag(void) override;
	void CreateCallTipWindow(SI::PRectangle rc) override;
	void AddToPopUp(const char *label, int cmd, bool enabled) override { }
	bool FineTickerRunning(TickReason reason) override { return this->Tickers[(int)reason].Enabled(); }
	void FineTickerStart(TickReason reason, int millis, int tolerance) override;
	void FineTickerCancel(TickReason reason) override { this->Tickers[(int)reason].Stop(); }
	bool SetIdle(bool on) override;
	bool ValidCodePage(int codePage) const override { return codePage == 0 || codePage == SurfaceTediOS::UTF8_CODE_PAGE; }
	std::string CaseMapString(const std::string &s, CaseMapping caseMapping) override;
	std::unique_ptr<SI::CaseFolder> CaseFolderForEncoding(void) override;
	std::string UTF8FromEncoded(std::string_view encoded) const override;
	std::string EncodedFromUTF8(std::string_view utf8) const override;

	template<typename FUNCTION> void Guard(FUNCTION Function);
	void EndDrag(void);
	void OnTick(Component *pSender);
	void OnIdle(Component *pSender);
	bool HasSomethingToCancel(void);

	EditorHost *pHost;
	int iDepth = 0;		//Of Guard().
	bool bCaptured = false;
	::Timer Tickers[TICK_REASONS];
	::Timer Idle;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

EditorEngine *EditorEngine::Create(EditorHost *pHost)
{
	StartScintilla();
	try{
		return new ScintillaEngine(pHost);
	}
	catch(...)
	{
		return NULL;
	}
}

ScintillaEngine::ScintillaEngine(EditorHost *pHost)
{
	this->pHost = pHost;
	this->wMain = static_cast<PaneHost *>(pHost);
	this->view.bufferedDraw = false;	//The form has a buffer already.
	for(int iTicker = 0; iTicker < TICK_REASONS; iTicker++)
	{
		this->Tickers[iTicker].Tick.Add(this, &ScintillaEngine::OnTick);
	}
	this->Idle.SetInterval(0);
	this->Idle.Tick.Add(this, &ScintillaEngine::OnIdle);
	this->WndProc(Message::SetCodePage, 0, 0);
}

ScintillaEngine::~ScintillaEngine(void)
{
	try{
		this->iDepth++;		//No events any more.
		this->Finalise();
	}
	catch(...)
	{
	}
}

template<typename FUNCTION> void ScintillaEngine::Guard(FUNCTION Function)
{
	this->iDepth++;
	try{
		Function();
	}
	catch(const std::bad_alloc &)
	{
		this->errorStatus = Scintilla::Status::BadAlloc;
	}
	catch(...)
	{
		this->errorStatus = Scintilla::Status::Failure;
	}
	if(--this->iDepth == 0)
	{
		this->pHost->Settled();
	}
}

long ScintillaEngine::Send(uint uMessage, size_t uFirst, long iSecond)
{
	long iResult = 0;
	this->Guard([&] { iResult = this->WndProc((Message)uMessage, uFirst, iSecond); });
	return iResult;
}

Scintilla::sptr_t ScintillaEngine::WndProc(Message iMessage, Scintilla::uptr_t wParam, Scintilla::sptr_t lParam)
{
	if(iMessage == Message::GrabFocus)
	{
		this->pHost->TakeFocus();
		return 0;
	}
	return ScintillaBase::WndProc(iMessage, wParam, lParam);
}

bool ScintillaEngine::SetLexer(const char *sName)
{
	Scintilla::ILexer5 *pLexer = NULL;
	this->Guard([&]
	{
		pLexer = (!sName || !*sName) ? NULL : (strcmp(sName, gLexGas.languageName) == 0) ? gLexGas.Create() : CreateLexer(sName);
		this->WndProc(Message::SetILexer, 0, (Scintilla::sptr_t)pLexer); //The document releases it.
	});
	return pLexer != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing:

void ScintillaEngine::Paint(Painter *pPainter, const Rect &rClip)
{
	bool bAbandoned = false;
	this->iDepth++; //The control raises no events while it is drawn.
	this->Guard([&]
	{
		SurfaceTediOS Surface(pPainter, this->pHost->Area());
		Surface.SetMode(SI::SurfaceMode(this->CodePage(), false));
		this->rcPaint = SI::PRectangle::FromInts(rClip.iX, rClip.iY, rClip.Right(), rClip.Bottom());
		this->paintingAllText = this->rcPaint.Contains(this->GetClientRectangle());
		this->paintState = PaintState::painting;
		ScintillaBase::Paint(&Surface, this->rcPaint);
	});
	this->iDepth--;
	//It found out that more has changed than what it was asked to draw, like a comment that goes on until the end of the text.
	bAbandoned = this->paintState == PaintState::abandoned;
	this->paintState = PaintState::notPainting;
	if(bAbandoned)
	{
		this->wMain.InvalidateAll();
	}
}

void ScintillaEngine::PaintTip(Painter *pPainter)
{
	this->Guard([&]
	{
		if(this->ct.wCallTip.Created())
		{
			SurfaceTediOS Surface(pPainter, static_cast<PaneHost *>(this->ct.wCallTip.GetID())->Area());
			Surface.SetMode(SI::SurfaceMode(this->ct.codePage, false));
			this->ct.PaintCT(&Surface);
		}
	});
}

void ScintillaEngine::CreateCallTipWindow(SI::PRectangle rc)
{
	if(!this->ct.wCallTip.Created())
	{
		PaneHost *pTip = this->pHost->Tip();
		if(!pTip)
		{
			throw std::bad_alloc();
		}
		this->ct.wCallTip = pTip;
	}
}

void ScintillaEngine::Resized(void)
{
	this->Guard([&] { this->ChangeSize(); });
}

//nMax is the last line, and the width has to have room for all of the longest line.
bool ScintillaEngine::ModifyScrollBars(Sci::Line nMax, Sci::Line nPage)
{
	const int iPage = (int)this->GetTextRectangle().Width();
	const int iWidth = this->Wrapping() ? 0 : std::max(this->scrollWidth, this->view.lineWidthMaxSeen) + SCROLL_MARGIN;
	return this->pHost->SetBars((int)nMax + 1, (int)nPage, iWidth, iPage);
}

void ScintillaEngine::ScrollToLine(int iLine)
{
	this->Guard([&]
	{
		this->ScrollTo(iLine);
	});
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Time:

void ScintillaEngine::FineTickerStart(TickReason reason, int millis, int tolerance)
{
	::Timer *pTicker = &this->Tickers[(int)reason];
	pTicker->Stop();
	pTicker->SetInterval(millis);
	pTicker->Start();
}

void ScintillaEngine::OnTick(Component *pSender)
{
	for(int iTicker = 0; iTicker < TICK_REASONS; iTicker++)
	{
		if(pSender == &this->Tickers[iTicker])
		{
			this->Guard([&] { this->TickFor((TickReason)iTicker); });
			return;
		}
	}
}

bool ScintillaEngine::SetIdle(bool on)
{
	if(on != this->idler.state)
	{
		this->idler.state = on;
		if(on)
		{
			this->Idle.Start();
		}
		else{
			this->Idle.Stop();
		}
	}
	return true;
}

//Colors text that can not be seen yet, or wraps it.
void ScintillaEngine::OnIdle(Component *pSender)
{
	this->Guard([&]
	{
		if(!SI::Editor::Idle())
		{
			this->SetIdle(false);
		}
	});
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Keys and mouse:

static KeyMod ModifiersOf(uint uModifiers)
{
	return (KeyMod)(((uModifiers & KEYMOD_SHIFT) ? (int)KeyMod::Shift : 0) | ((uModifiers & KEYMOD_CTRL) ? (int)KeyMod::Ctrl : 0)
		| ((uModifiers & KEYMOD_ALT) ? (int)KeyMod::Alt : 0));
}

//The rows of the keyboard, from the key that each one starts with.
static Keys KeyOf(uint uKey)
{
	static const struct {
		uint uFirst;
		const char *sKeys;
	} Rows[] = { { KEY_1, "1234567890" }, { KEY_Q, "QWERTYUIOP[]" }, { KEY_A, "ASDFGHJKL" }, { 43, "\\ZXCVBNM,./" } };

	switch(uKey)
	{
		case KEY_ARROWDOWN:		return Keys::Down;
		case KEY_ARROWUP:		return Keys::Up;
		case KEY_ARROWLEFT:		return Keys::Left;
		case KEY_ARROWRIGHT:	return Keys::Right;
		case KEY_HOME:			return Keys::Home;
		case KEY_END:			return Keys::End;
		case KEY_PAGEUP:		return Keys::Prior;
		case KEY_PAGEDOWN:		return Keys::Next;
		case KEY_DELETE:		return Keys::Delete;
		case KEY_INSERT:		return Keys::Insert;
		case KEY_ESCAPE:		return Keys::Escape;
		case KEY_BACKSPACE:		return Keys::Back;
		case KEY_TAB:			return Keys::Tab;
		case KEY_RETURN:		return Keys::Return;
		case 13:				//= and +
		case 78:				return Keys::Add;
		case 12:				//- and _
		case 74:				return Keys::Subtract;
	}
	for(const auto &Row : Rows)
	{
		if(uKey >= Row.uFirst && uKey < Row.uFirst + strlen(Row.sKeys))
		{
			return (Keys)Row.sKeys[uKey - Row.uFirst];
		}
	}
	return (Keys)0;
}

bool ScintillaEngine::HasSomethingToCancel(void)
{
	return this->ac.Active() || this->ct.inCallTipMode || !this->sel.Empty() || this->sel.Count() > 1;
}

bool ScintillaEngine::Key(const KEYPRESS *pKey)
{
	bool bUsed = false;
	this->Guard([&]
	{
		const KeyMod Modifiers = ModifiersOf(pKey->uModifiers);
		const Keys Which = KeyOf(pKey->uKey);
		const bool bText = pKey->cCharacter >= ' ' && pKey->cCharacter != 127;
		if(Which == Keys::Escape && this->inDragDrop == DragDrop::dragging)
		{
			this->ChangeMouseCapture(false);
			this->EndDrag();
			bUsed = true;
			return;
		}
		if(Which == Keys::Escape)
		{
			//Otherwise it is for the form, which can close with it.
			bUsed = this->HasSomethingToCancel();
			const bool bPopup = this->ac.Active() || this->ct.inCallTipMode;
			if(bUsed)
			{
				this->KeyDownWithModifiers(Which, Modifiers, nullptr);
			}
			if(bUsed && !bPopup)
			{
				this->SetEmptySelection(this->sel.MainCaret());
			}
			return;
		}
		if(Which == Keys::Tab && this->pdoc->IsReadOnly())
		{
			return; //To the next control.
		}
		if(Which != (Keys)0 && !bText)
		{
			this->KeyDownWithModifiers(Which, Modifiers, &bUsed);
		}
		if(!bUsed && bText)
		{
			const char cChar = (char)pKey->cCharacter;
			const std::string_view Typed(&cChar, 1);
			this->InsertCharacter(this->IsUnicodeMode() ? std::string_view(this->UTF8FromEncoded(Typed)) : Typed, Scintilla::CharacterSource::DirectInput);
			bUsed = true;
		}
	});
	return bUsed;
}

void ScintillaEngine::Mouse(MOUSEACTION Action, int iX, int iY, uint uModifiers)
{
	this->Guard([&]
	{
		const SI::Point At = SI::Point::FromInts(iX, iY);
		const KeyMod Modifiers = ModifiersOf(uModifiers);
		switch(Action)
		{
			case MOUSEACTION_DOWN:	this->ButtonDownWithModifiers(At, GetTickCount(), Modifiers); break;
			case MOUSEACTION_RIGHT:
				if(!this->PointInSelection(At) && !this->PointInSelMargin(At))
				{
					this->CancelModes();
					this->SetEmptySelection(this->PositionFromLocation(At));
				}
				this->RightButtonDownWithModifiers(At, GetTickCount(), Modifiers);
				break;
			case MOUSEACTION_MOVE:	this->ButtonMoveWithModifiers(At, GetTickCount(), Modifiers); break;
			case MOUSEACTION_UP:
				this->ButtonUpWithModifiers(At, GetTickCount(), Modifiers);
				this->EndDrag();
				break;
			case MOUSEACTION_LEAVE:	this->MouseLeave(); break;
		}
	});
}

//Also when the text was dropped: this takes the mark away that says where it would go.
void ScintillaEngine::EndDrag(void)
{
	this->SetDragPosition(SI::SelectionPosition(Sci::invalidPosition));
	this->drag.Clear();
	this->inDragDrop = DragDrop::none;
}

//The text is dropped in the same editor. With the mouse, which Scintilla has just let go, its button up does the rest.
void ScintillaEngine::StartDrag(void)
{
	this->ChangeMouseCapture(true);
	this->CopySelectionRange(&this->drag);
	this->inDragDrop = DragDrop::dragging;
}

void ScintillaEngine::SetFocused(bool bFocused)
{
	if(this->hasFocus != bFocused)
	{
		this->Guard([&] { this->SetFocusState(bFocused); });
	}
}

void ScintillaEngine::ClickTip(int iX, int iY)
{
	this->Guard([&]
	{
		this->ct.MouseClick(SI::Point::FromInts(iX, iY));
		this->CallTipClick();
	});
}

void ScintillaEngine::ListChanged(bool bActivated)
{
	if(this->iDepth == 0 && this->ac.Active()) //Not when Scintilla did it.
	{
		this->Guard([&]
		{
			SI::ListBoxEvent Event(bActivated ? SI::ListBoxEvent::EventType::doubleClick : SI::ListBoxEvent::EventType::selectionChange);
			this->ListNotify(&Event);
		});
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The clipboard, which has code page 437 and "\n" between the lines:

void ScintillaEngine::Copy(void)
{
	if(!this->sel.Empty())
	{
		SI::SelectionText Selected;
		this->CopySelectionRange(&Selected);
		this->CopyToClipboard(Selected);
	}
}

void ScintillaEngine::CopyToClipboard(const SI::SelectionText &selectedText)
{
	std::string Text = SI::Document::TransformLineEnds(selectedText.AsView(), Scintilla::EndOfLine::Lf);
	if(selectedText.codePage == SurfaceTediOS::UTF8_CODE_PAGE)
	{
		Text = this->EncodedFromUTF8(Text);
	}
	if(!Clipboard::SetText(Text.data(), Text.size(), &guOwnChange))
	{
		throw std::bad_alloc();
	}
	gbRectangular = selectedText.rectangular;
	gbLines = selectedText.lineCopy;
}

void ScintillaEngine::Paste(void)
{
	uint uLength;
	std::unique_ptr<char, void (*)(void *)> pText(Clipboard::GetText(&uLength), free);
	if(!pText)
	{
		return;
	}
	std::string Text(pText.get(), uLength);
	if(this->IsUnicodeMode())
	{
		Text = this->UTF8FromEncoded(Text);
	}
	if(this->convertPastes)
	{
		Text = SI::Document::TransformLineEnds(Text, this->pdoc->eolMode);
	}
	const bool bOwn = Clipboard::Changes() == guOwnChange;
	const PasteShape Shape = (bOwn && gbRectangular) ? PasteShape::rectangular : (bOwn && gbLines) ? PasteShape::line : PasteShape::stream;
	SI::UndoGroup Group(this->pdoc);
	this->ClearSelection(this->multiPasteMode == Scintilla::MultiPaste::Each);
	this->InsertPasteShape(Text, Shape);
	this->EnsureCaretVisible();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Characters:

std::string ScintillaEngine::UTF8FromEncoded(std::string_view encoded) const
{
	TextBuffer Out;
	for(char cChar : encoded)
	{
		if((byte)cChar < 128)
		{
			Out.Add(cChar);
		}
		else{
			Charset::AddUTF8(&Out, Charset::FromFont((byte)cChar));
		}
	}
	return std::string(Out.Text(), Out.Length());
}

std::string ScintillaEngine::EncodedFromUTF8(std::string_view utf8) const
{
	TextBuffer Out;
	const char *pText = utf8.data();
	const char *const pEnd = pText + utf8.size();
	while(pText < pEnd)
	{
		if((byte)*pText < 128)
		{
			Out.Add(*pText++);
		}
		else{
			Charset::AddForFont(&Out, Charset::NextUTF8(&pText, pEnd));
		}
	}
	return std::string(Out.Text(), Out.Length());
}

std::string ScintillaEngine::CaseMapString(const std::string &s, CaseMapping caseMapping)
{
	if(!this->IsUnicodeMode() || caseMapping == CaseMapping::same)
	{
		return SI::Editor::CaseMapString(s, caseMapping);
	}
	return SI::CaseConvertString(s, (caseMapping == CaseMapping::upper) ? SI::CaseConversion::upper : SI::CaseConversion::lower);
}

std::unique_ptr<SI::CaseFolder> ScintillaEngine::CaseFolderForEncoding(void)
{
	return this->IsUnicodeMode() ? std::make_unique<SI::CaseFolderUnicode>() : SI::Editor::CaseFolderForEncoding();
}

void ScintillaEngine::NotifyParent(Scintilla::NotificationData scn)
{
	this->pHost->Notify(&scn);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
