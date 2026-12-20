////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMTEST_CONTROLS_H_
#define _FORMTEST_CONTROLS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The second test form of FORMTEST: every control of phases 4 and 5. A menu bar with shortcuts, check boxes, a combo
        box, a progress bar, a list, a tree that fills a part when it is opened, a status bar, and the dialogs.
        What happens is printed, for the serial log. The list and the tree select more than one item, and the items
        of the list can be dragged onto the tree with either button: Ctrl copies, Shift moves, the right button asks.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LIST_ITEMS		30

class ControlsForm : public Form {
public:
	ControlsForm(void)
	{
		this->SetText("All controls");
		this->SetClientSize(600, 420);
		this->SetMinimumSize(480, 360);
		this->uTicks = 0;

		//The menu bar.
		ContextMenu *pFile = this->Menu.Add("&File");
		pFile->Add("&Open...", this, &ControlsForm::OnOpen)->SetShortcut(KEY_O, KEYMOD_CTRL);
		pFile->Add("Save &as...", this, &ControlsForm::OnSave)->SetShortcut(KEY_S, KEYMOD_CTRL);
		pFile->AddSeparator();
		pFile->Add("&Close", this, &ControlsForm::OnClose)->SetShortcut(KEY_W, KEYMOD_CTRL);
		ContextMenu *pDialogs = this->Menu.Add("&Dialogs");
		pDialogs->Add("&Message", this, &ControlsForm::OnMessage)->SetShortcut(KEY_F2, 0);
		pDialogs->Add("&Question", this, &ControlsForm::OnQuestion);
		pDialogs->Add("&Input", this, &ControlsForm::OnInput)->SetShortcut(KEY_F3, 0);
		ContextMenu *pView = this->Menu.Add("&View");
		this->StatusItem = pView->Add("&Status bar", this, &ControlsForm::OnToggleStatus);
		this->StatusItem->SetChecked(true);
		this->SetMainMenu(&this->Menu);

		this->Status.SetText("Ready");
		this->iTimePanel = this->Status.AddPanel(90);
		this->SetStatusBar(&this->Status);

		const Rect rContent = this->ContentRect();
		const int iTop = rContent.iY + 10;

		//Options in a group.
		this->Options.SetText("Options");
		this->Options.SetBorderStyle(PANELBORDER_GROUP);
		this->Options.SetBounds(12, iTop, 200, 128);
		this->ShowProgress.SetText("Display the progress");
		this->ShowProgress.SetChecked(true);
		this->ShowProgress.SetLocation(6, 4);
		this->ShowProgress.CheckedChanged.Add(this, &ControlsForm::OnShowProgress);
		this->EnableList.SetText("Enable the list");
		this->EnableList.SetChecked(true);
		this->EnableList.SetLocation(6, 30);
		this->EnableList.CheckedChanged.Add(this, &ControlsForm::OnEnableList);
		this->Colors.SetBounds(6, 60, 170, 24);
		this->Colors.Add("Gray");
		this->Colors.Add("Red");
		this->Colors.Add("Green");
		this->Colors.Add("Blue");
		this->Colors.SetSelectedIndex(0);
		this->Colors.SelectedIndexChanged.Add(this, &ControlsForm::OnColor);
		this->Options.Add(&this->ShowProgress);
		this->Options.Add(&this->EnableList);
		this->Options.Add(&this->Colors);

		this->Progress.SetBounds(12, iTop + 140, 200, 20);
		this->Progress.SetShowText(true);

		this->MessageButton.SetText("&Message");
		this->MessageButton.SetBounds(12, iTop + 172, 96, 26);
		this->MessageButton.Click.Add(this, &ControlsForm::OnMessage);
		this->InputButton.SetText("&Input");
		this->InputButton.SetBounds(116, iTop + 172, 96, 26);
		this->InputButton.Click.Add(this, &ControlsForm::OnInput);
		this->OpenButton.SetText("&Open...");
		this->OpenButton.SetBounds(12, iTop + 204, 96, 26);
		this->OpenButton.Click.Add(this, &ControlsForm::OnOpen);
		this->SaveButton.SetText("Sa&ve...");
		this->SaveButton.SetBounds(116, iTop + 204, 96, 26);
		this->SaveButton.Click.Add(this, &ControlsForm::OnSave);

		//A list with more items than fit.
		this->List.SetBounds(224, iTop, 170, rContent.iHeight - 20);
		this->List.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_BOTTOM);
		for(int iItem = 1; iItem <= LIST_ITEMS; iItem++)
		{
			char sItem[16];
			snprintf(sItem, sizeof(sItem), "Item %d", iItem);
			const int iIndex = this->List.Add(sItem, NULL, (iItem % 5) ? ICON_FILE : ICON_DIRECTORY);
			snprintf(sItem, sizeof(sItem), "%d", iItem * 10);
			this->List.SetItemDetail(iIndex, sItem);
		}
		this->List.SelectedIndexChanged.Add(this, &ControlsForm::OnListSelect);
		this->List.ItemActivated.Add(this, &ControlsForm::OnListActivate);
		this->List.SetMultiSelect(true);
		this->List.ItemDrag.Add(this, &ControlsForm::OnListDrag);

		//A tree, of which one part is filled when it opens.
		this->Tree.SetBounds(404, iTop, 184, rContent.iHeight - 20);
		this->Tree.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		TreeNode *pFruits = this->Tree.Add("Fruits", NULL, ICON_DIRECTORY);
		pFruits->Add("Apple", NULL, ICON_FILE);
		pFruits->Add("Banana", NULL, ICON_FILE);
		pFruits->Add("Cherry", NULL, ICON_FILE);
		pFruits->Expand();
		this->Later = this->Tree.Add("Vegetables", NULL, ICON_DIRECTORY);
		this->DropNode = NULL;
		this->Later->SetHasChildren(true);
		this->Tree.Add("Nuts", NULL, ICON_DIRECTORY)->Add("Walnut", NULL, ICON_FILE);
		this->Tree.AfterSelect.Add(this, &ControlsForm::OnTreeSelect);
		this->Tree.BeforeExpand.Add(this, &ControlsForm::OnTreeExpand);
		this->Tree.SetAllowDrop(true);
		this->Tree.SetMultiSelect(true);
		this->Tree.DragOver.Add(this, &ControlsForm::OnTreeDragOver);
		this->Tree.DragDrop.Add(this, &ControlsForm::OnTreeDrop);
		this->DropMenu.Add("&Move here", this, &ControlsForm::OnDropMove);
		this->DropMenu.Add("&Copy here", this, &ControlsForm::OnDropCopy);
		this->DropMenu.AddSeparator();
		this->DropMenu.Add("Cancel");

		this->Add(&this->Options);
		this->Add(&this->Progress);
		this->Add(&this->MessageButton);
		this->Add(&this->InputButton);
		this->Add(&this->OpenButton);
		this->Add(&this->SaveButton);
		this->Add(&this->List);
		this->Add(&this->Tree);

		this->Ticker.SetInterval(250);
		this->Ticker.Tick.Add(this, &ControlsForm::OnTick);
		this->Ticker.Start();
	}

private:
	void Log(const char *sWhat)
	{
		printf("FormTest %u: %s\n", GetProcessId(), sWhat);
		this->Status.SetText(sWhat);
	}

	void OnTick(Component *pSender)
	{
		this->uTicks++;
		this->Progress.SetValue((this->uTicks * 2) % 101);
		SystemTime Time;
		GetTime(&Time);
		char sTime[PREFERENCES_TEXT_SIZE];
		Application::Prefs()->FormatTime(&Time, true, sTime, sizeof(sTime));
		this->Status.SetPanelText(this->iTimePanel, sTime);
	}

	void OnShowProgress(Component *pSender)
	{
		this->Progress.SetVisible(this->ShowProgress.Checked());
		this->Log(this->ShowProgress.Checked() ? "progress displayed" : "progress hidden");
	}

	void OnEnableList(Component *pSender)
	{
		this->List.SetEnabled(this->EnableList.Checked());
		this->Log(this->EnableList.Checked() ? "list enabled" : "list disabled");
	}

	void OnColor(Component *pSender)
	{
		static const uint gColors[4] = { COLOR_PARENT, RGB(250, 215, 215), RGB(215, 245, 215), RGB(210, 225, 250) };
		const int iColor = this->Colors.SelectedIndex();
		this->Options.SetBackColor(gColors[(iColor >= 0 && iColor < 4) ? iColor : 0]);
		this->Options.Invalidate();
		char sText[48];
		snprintf(sText, sizeof(sText), "color %s", this->Colors.SelectedText());
		this->Log(sText);
	}

	void OnListSelect(Component *pSender)
	{
		char sText[64];
		snprintf(sText, sizeof(sText), "list %s, %d selected", this->List.SelectedText(), this->List.SelectedCount());
		this->Log(sText);
	}

	void OnListDrag(Component *pSender)
	{
		this->DoDragDrop(&this->List);
	}

	void OnTreeDragOver(Component *pSender)
	{
		const uint uModifiers = this->DragModifiers();
		this->SetDragEffect(!this->Tree.DropNode() ? DRAG_NONE : (uModifiers & KEYMOD_CTRL) ? DRAG_COPY : DRAG_MOVE);
	}

	void OnTreeDrop(Component *pSender)
	{
		this->DropNode = this->Tree.DropNode();
		if(this->DragButton() == MOUSEBUTTON_RIGHT)
		{
			this->DropMenu.Show(&this->Tree, this->DragX(), this->DragY());
			return;
		}
		this->Dropped(this->DragEffect() == DRAG_COPY ? "copied" : "moved");
	}

	void OnDropMove(Component *pSender)
	{
		this->Dropped("moved");
	}

	void OnDropCopy(Component *pSender)
	{
		this->Dropped("copied");
	}

	void Dropped(const char *sHow)
	{
		char sText[64];
		snprintf(sText, sizeof(sText), "%d items %s to %s", this->List.SelectedCount(), sHow, this->DropNode->Text());
		this->Log(sText);
	}

	void OnListActivate(Component *pSender)
	{
		char sText[48];
		snprintf(sText, sizeof(sText), "You opened %s.", this->List.SelectedText());
		this->Log("list activated");
		MessageBox::Show(this, sText, "List", MB_OK, ICON_INFORMATION);
	}

	void OnTreeSelect(Component *pSender)
	{
		TreeNode *pNode = this->Tree.SelectedNode();
		char sText[64];
		snprintf(sText, sizeof(sText), "tree %s, %d selected", pNode ? pNode->Text() : "none", this->Tree.SelectedCount());
		this->Log(sText);
	}

	void OnTreeExpand(Component *pSender)
	{
		TreeNode *pNode = this->Tree.ExpandingNode();
		if(pNode == this->Later && !pNode->FirstChild())
		{
			pNode->Add("Carrot", NULL, ICON_FILE);
			pNode->Add("Pea", NULL, ICON_FILE);
			pNode->Add("Potato", NULL, ICON_FILE);
			this->Log("tree filled Vegetables");
		}
	}

	void OnMessage(Component *pSender)
	{
		this->Log("message");
		MessageBox::Show(this, "This is a message box. It waits until OK is clicked, and the form behind it takes no "
			"input meanwhile. Long lines are wrapped.", "Message", MB_OK, ICON_INFORMATION);
		this->Log("message closed");
	}

	void OnQuestion(Component *pSender)
	{
		const int iResult = MessageBox::Show(this, "Do you like it?", "Question", MB_YESNOCANCEL, ICON_QUESTION);
		this->Log((iResult == DIALOG_YES) ? "answer yes" : (iResult == DIALOG_NO) ? "answer no" : "answer cancel");
	}

	void OnInput(Component *pSender)
	{
		char sName[40] = "Ada";
		if(InputBox::Show(this, "Input", "What is your name?", sName, sizeof(sName)))
		{
			char sText[64];
			snprintf(sText, sizeof(sText), "input %s", sName);
			this->Log(sText);
		}
		else{
			this->Log("input cancelled");
		}
	}

	void OnOpen(Component *pSender)
	{
		OpenFileDialog Dialog;
		if(Dialog.ShowDialog(this) == DIALOG_OK)
		{
			char sText[APPLICATION_MAX_PATH + 8];
			snprintf(sText, sizeof(sText), "open %s", Dialog.FileName());
			this->Log(sText);
		}
		else{
			this->Log("open cancelled");
		}
	}

	void OnSave(Component *pSender)
	{
		SaveFileDialog Dialog;
		Dialog.SetFileName("New.txt");
		if(Dialog.ShowDialog(this) == DIALOG_OK)
		{
			char sText[APPLICATION_MAX_PATH + 8];
			snprintf(sText, sizeof(sText), "save %s", Dialog.FileName());
			this->Log(sText);
		}
		else{
			this->Log("save cancelled");
		}
	}

	void OnToggleStatus(Component *pSender)
	{
		const bool bShow = !this->StatusItem->Checked();
		this->StatusItem->SetChecked(bShow);
		this->Status.SetVisible(bShow);
		printf("FormTest %u: status bar %s\n", GetProcessId(), bShow ? "displayed" : "hidden");
	}

	void OnClose(Component *pSender)
	{
		this->Log("controls closed");
		this->Close();
	}

	MainMenu Menu;
	MenuItem *StatusItem;
	StatusBar Status;
	int iTimePanel;
	Panel Options;
	CheckBox ShowProgress;
	CheckBox EnableList;
	ComboBox Colors;
	ProgressBar Progress;
	Button MessageButton;
	Button InputButton;
	Button OpenButton;
	Button SaveButton;
	ListBox List;
	TreeView Tree;
	TreeNode *Later;
	TreeNode *DropNode;			//Where the right button dropped, while its menu is open.
	ContextMenu DropMenu;
	Timer Ticker;
	uint uTicks;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
