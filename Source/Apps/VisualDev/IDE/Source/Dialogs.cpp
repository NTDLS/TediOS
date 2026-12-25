////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_DIALOGS_CPP_
#define _VISUALDEV_DIALOGS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The dialogs, see Dialogs.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/sprintf.H"
#include "../../../../Common/Application/API.h"
#include "../../../../Common/Text/Text.h"

#include "../../../ApplicationBuilder/Source/Files.h"
#include "Dialogs.h"
#include "FileTools.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MARGIN			12
#define BUTTON_WIDTH	90
#define BUTTON_HEIGHT	26
#define BOX_HEIGHT		24
#define MAX_LIST_TEXT	2000	//Characters of a list of directories, defines or options.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

DialogForm::DialogForm(const char *sTitle, int iWidth, int iHeight)
{
	this->SetText(sTitle);
	this->SetBorderStyle(FORMBORDER_FIXED);
	this->SetClientSize(iWidth, iHeight);
	this->SetCanMinimize(false);
	this->SetCanMaximize(false);
	this->SetShowInTaskbar(false);
}

void DialogForm::AddLabel(Control *pParent, Label *pLabel, const char *sText, int iX, int iY)
{
	pLabel->SetText(sText);
	pLabel->SetLocation(iX, iY);
	pParent->Add(pLabel);
}

void DialogForm::AddText(Control *pParent, TextBox *pBox, int iX, int iY, int iWidth, const char *sText)
{
	pBox->SetMaxLength(MAX_LIST_TEXT);
	pBox->SetBounds(iX, iY, iWidth, BOX_HEIGHT);
	pBox->SetText(sText);
	pParent->Add(pBox);
}

void DialogForm::AddCheck(Control *pParent, CheckBox *pBox, const char *sText, int iX, int iY, bool bChecked)
{
	pBox->SetText(sText);
	pBox->SetLocation(iX, iY);
	pBox->SetChecked(bChecked);
	pParent->Add(pBox);
}

void DialogForm::AddButton(Button *pButton, const char *sText, int iFromRight)
{
	pButton->SetText(sText);
	pButton->SetBounds(this->ClientWidth() - (iFromRight + 1) * (BUTTON_WIDTH + MARGIN), this->ClientHeight() - MARGIN - BUTTON_HEIGHT, BUTTON_WIDTH,
		BUTTON_HEIGHT);
	this->Add(pButton);
}

void DialogForm::AddOkCancel(const char *sOk)
{
	this->AddButton(&this->OkButton, sOk, 1);
	this->AddButton(&this->StopButton, "Cancel", 0);
	this->StopButton.SetDialogResult(DIALOG_CANCEL);
	this->SetAcceptButton(&this->OkButton);
	this->SetCancelButton(&this->StopButton);
}

void DialogForm::Warn(const char *sText)
{
	MessageBox::Show(this, sText, this->Text(), MB_OK, ICON_WARNING);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A new project.

NewProjectForm::NewProjectForm(const char *sLocation) : DialogForm("New project", 520, 380)
{
	const int iWidth = 520 - 2 * MARGIN;
	this->AddLabel(this, &this->TemplateLabel, "Kind of project:", MARGIN, MARGIN);
	this->Templates.SetBounds(MARGIN, 34, iWidth, 150);
	this->Templates.SelectedIndexChanged.Add(this, &NewProjectForm::OnTemplate);
	this->Templates.ItemActivated.Add(this, &NewProjectForm::OnOk);
	this->Add(&this->Templates);
	this->Description.SetAutoSize(false);
	this->Description.SetBounds(MARGIN, 190, iWidth, 20);
	this->Add(&this->Description);
	this->AddLabel(this, &this->NameLabel, "Name:", MARGIN, 218);
	this->AddText(this, &this->NameBox, MARGIN, 238, iWidth);
	this->NameBox.SetMaxLength(64);
	this->AddLabel(this, &this->LocationLabel, "Location, the project gets a directory of its own there:", MARGIN, 272);
	this->AddText(this, &this->LocationBox, MARGIN, 292, iWidth, sLocation);
	this->AddOkCancel("Create");
	this->OkButton.Click.Add(this, &NewProjectForm::OnOk);
	this->LoadTemplates();
	this->Templates.SetSelectedIndex(0);
	this->NameBox.Focus();
}

static int CompareTemplates(const PROJECTTEMPLATE &First, const PROJECTTEMPLATE &Second)
{
	return First.iOrder - Second.iOrder;
}

void NewProjectForm::LoadTemplates(void)
{
	char sDirectory[APPLICATION_MAX_PATH];
	if(!FindSystemFile("AppData\\VisualDev\\Templates", sDirectory))
	{
		return;
	}
	List<String> Names;
	FileTools::ListDirectory(sDirectory, true, &Names);
	for(uint uName = 0; uName < Names.Count(); uName++)
	{
		DataDocument Document;
		const String Path = String(sDirectory) + "\\" + Names[uName];
		if(Document.Load((Path + "\\Project" PROJECT_EXTENSION).Text(), DATA_FORMAT_JSON))
		{
			PROJECTTEMPLATE New;
			New.Path = Path;
			New.Title = Document.GetText("title", Names[uName].Text());
			New.Description = Document.GetText("description", "");
			New.iOrder = Document.GetInt("order", 100);
			this->Found.Add(New);
		}
	}
	this->Found.Sort(CompareTemplates);
	for(uint uTemplate = 0; uTemplate < this->Found.Count(); uTemplate++)
	{
		(void)this->Templates.Add(this->Found[uTemplate].Title.Text(), NULL, ICON_APPLICATION);
	}
}

void NewProjectForm::OnTemplate(Component *pSender)
{
	const int iTemplate = this->Templates.SelectedIndex();
	this->Description.SetText((iTemplate >= 0) ? this->Found[iTemplate].Description.Text() : "");
}

//What every file of a template can have in its text: $name$. In the names of files that is _name_, because "$" is not valid on a CD.
static String Fill(const String &Text, const char *sFind, const String &Name)
{
	const uint uFind = strlen(sFind);
	String Out;
	for(const char *sText = Text.Text(); *sText; )
	{
		if(strncmp(sText, sFind, uFind) == 0)
		{
			Out += Name;
			sText += uFind;
		}
		else{
			Out += *sText++;
		}
	}
	return Out;
}

bool NewProjectForm::Create(const String &Template, const String &Directory, const String &Name, String *pWhy)
{
	const String Path = Directory + "\\" + Name + PROJECT_EXTENSION;
	String Text;
	if(!FileTools::ReadText(Template + "\\Project" PROJECT_EXTENSION, &Text, pWhy) || !FileTools::MakeDirectory(Directory, pWhy)
		|| !FileTools::WriteText(Path, Fill(Text, "$name$", Name), pWhy))
	{
		return false;
	}
	Project New;
	Project Old;		//Of the template, which still has the "$name$" in the names of files.
	if(!New.Load(Path.Text(), pWhy) || !Old.Load((Template + "\\Project" PROJECT_EXTENSION).Text(), pWhy))
	{
		return false;
	}
	for(uint uFolder = 0; uFolder < Old.Folders.Count(); uFolder++)
	{
		const List<String> &Names = Old.Folders[uFolder].Files;
		for(uint uFile = 0; uFile < Names.Count(); uFile++)
		{
			const String To = New.FullPath(Fill(Names[uFile], "$name$", Name));
			if(!FileTools::ReadText(Template + "\\" + Fill(Names[uFile], "$name$", "_name_"), &Text, pWhy) || !FileTools::MakeDirectory(Files::Directory(To), pWhy)
				|| !FileTools::WriteText(To, Fill(Text, "$name$", Name), pWhy))
			{
				return false;
			}
		}
	}
	this->Result = Path;
	return New.Save(pWhy); //Without what only a template has.
}

void NewProjectForm::OnOk(Component *pSender)
{
	const String Name(this->NameBox.Text());
	const int iTemplate = this->Templates.SelectedIndex();
	if(iTemplate < 0)
	{
		this->Warn("There are no templates, they are in \\AppData\\VisualDev\\Templates.");
		return;
	}
	//It is also in the names of files, and in the text of the source.
	bool bValid = !Name.IsEmpty() && Name.Text()[0] != ' ' && Name.Last() != ' ';
	for(const char *sText = Name.Text(); *sText; sText++)
	{
		bValid = bValid && (TextDocument::IsWordChar(*sText) || *sText == ' ' || *sText == '-') && (byte)*sText < 128;
	}
	if(!bValid)
	{
		this->Warn("Type a name for the project, with letters, digits, spaces, \"-\" and \"_\".");
		this->NameBox.Focus();
		return;
	}
	char sDirectory[APPLICATION_MAX_PATH];
	if(!this->LocationBox.Text()[0] || !FullPath((String(this->LocationBox.Text()) + "\\" + Name).Text(), sDirectory))
	{
		this->Warn("Type where the project goes, like C:\\Projects.");
		this->LocationBox.Focus();
		return;
	}
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(sDirectory, &Info))
	{
		this->Warn((String(sDirectory) + " exists already. Use another name.").Text());
		this->NameBox.Focus();
		return;
	}
	String Why;
	if(!this->Create(this->Found[iTemplate].Path, sDirectory, Name, &Why))
	{
		this->Warn(Why.Text());
		return;
	}
	this->SetDialogResult(DIALOG_OK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The settings of the project.

//"A; B" in a text box is a list in the project.
static String JoinList(const List<String> &Items)
{
	String Out;
	for(uint uItem = 0; uItem < Items.Count(); uItem++)
	{
		Out += uItem ? "; " : "";
		Out += Items[uItem];
	}
	return Out;
}

static List<String> SplitList(const char *sText, bool bPaths)
{
	List<String> Out;
	String Item;
	for(;; sText++)
	{
		if(*sText == ';' || *sText == '\0')
		{
			while(Item.Last() == ' ')
			{
				Item = Item.Start(Item.Length() - 1);
			}
			if(!Item.IsEmpty())
			{
				Out.Add(Item);
			}
			Item = String();
			if(!*sText)
			{
				return Out;
			}
		}
		else if(*sText != ' ' || !Item.IsEmpty())
		{
			Item += (bPaths && *sText == '/') ? '\\' : *sText;
		}
	}
}

static const char * const gStandards[] = { "gnu++98", "gnu++11", "gnu++14", "gnu++17", "gnu++20", "gnu++23" };

SettingsForm::SettingsForm(Project *pProject) : DialogForm("Project settings", 560, 380)
{
	static const char * const gPages[SETTINGS_PAGES] = { "General", "C/C++", "Link" };
	this->pProject = pProject;
	this->Pages.SetBounds(MARGIN, MARGIN, 560 - 2 * MARGIN, TABSTRIP_HEIGHT);
	this->Pages.SelectedIndexChanged.Add(this, &SettingsForm::OnPage);
	this->Add(&this->Pages);
	for(int iPage = 0; iPage < SETTINGS_PAGES; iPage++)
	{
		(void)this->Pages.Add(gPages[iPage]);
		this->Page[iPage].SetBounds(MARGIN, MARGIN + TABSTRIP_HEIGHT, 560 - 2 * MARGIN, 290);
		this->Page[iPage].SetVisible(iPage == 0);
		this->Add(&this->Page[iPage]);
	}

	//A label above each box.
	const struct {
		int iPage;
		const char *sText;
		TextBox *pBox;
		String Value;
	} Boxes[] = {
		{ 0, "Name of the project:", &this->NameBox, pProject->Name },
		{ 0, "Output file, .bxe for an application or .bxl for a library:", &this->OutputBox, pProject->Output },
		{ 0, "Directory for the objects:", &this->IntermediateBox, pProject->Intermediate },
		{ 0, "Arguments to run it with:", &this->ArgumentsBox, pProject->Arguments },
		{ 1, "Header directories, with \";\" between them:", &this->HeadersBox, JoinList(pProject->Headers) },
		{ 1, "Defines, like DEBUG; SIZE=10:", &this->DefinesBox, JoinList(pProject->Defines) },
		{ 1, "More options for the compiler:", &this->CompilerBox, pProject->CompilerOptions },
		{ 2, "Libraries besides those of TediOS, like MYLIB for MYLIB.BXL:", &this->LibrariesBox, JoinList(pProject->Libraries) },
		{ 2, "Directories with libraries:", &this->DirectoriesBox, JoinList(pProject->LibraryDirectories) },
		{ 2, "More options for the linker:", &this->LinkerBox, pProject->LinkerOptions }
	};
	int iTops[SETTINGS_PAGES] = { 10, 10, 10 };
	const int iWidth = 560 - 4 * MARGIN;
	uint uLabel = 0;
	for(uint uBox = 0; uBox < sizeof(Boxes) / sizeof(Boxes[0]); uBox++)
	{
		int *pTop = &iTops[Boxes[uBox].iPage];
		Panel *pPage = &this->Page[Boxes[uBox].iPage];
		this->AddLabel(pPage, &this->Labels[uLabel++], Boxes[uBox].sText, MARGIN, *pTop);
		this->AddText(pPage, Boxes[uBox].pBox, MARGIN, *pTop + 20, iWidth, Boxes[uBox].Value.Text());
		*pTop += 54;
	}

	const int iTop = iTops[1];
	const int iHalf = iWidth / 2;
	this->AddLabel(&this->Page[1], &this->Labels[uLabel++], "Standard of C++:", MARGIN, iTop);
	this->AddLabel(&this->Page[1], &this->Labels[uLabel++], "Optimize:", MARGIN + iHalf, iTop);
	int iStandard = -1;
	for(uint uStandard = 0; uStandard < sizeof(gStandards) / sizeof(gStandards[0]); uStandard++)
	{
		(void)this->StandardBox.Add(gStandards[uStandard]);
		iStandard = pProject->Standard.Is(gStandards[uStandard]) ? (int)uStandard : iStandard;
	}
	if(iStandard < 0)
	{
		iStandard = this->StandardBox.Add(pProject->Standard.Text()); //Another one was written in the file.
	}
	this->StandardBox.SetBounds(MARGIN, iTop + 20, iHalf - MARGIN, BOX_HEIGHT);
	this->StandardBox.SetSelectedIndex(iStandard);
	this->Page[1].Add(&this->StandardBox);
	(void)this->OptimizeBox.Add("Nothing, compiles faster");
	(void)this->OptimizeBox.Add("Speed");
	(void)this->OptimizeBox.Add("Size");
	this->OptimizeBox.SetBounds(MARGIN + iHalf, iTop + 20, iHalf, BOX_HEIGHT);
	this->OptimizeBox.SetSelectedIndex(pProject->eOptimize);
	this->Page[1].Add(&this->OptimizeBox);
	this->AddCheck(&this->Page[1], &this->WarningsBox, "Warnings (-Wall)", MARGIN, iTop + 54, pProject->bWarnings);
	this->AddCheck(&this->Page[1], &this->DebugBox, "Debug information (-g)", MARGIN + iHalf, iTop + 54, pProject->bDebug);

	this->AddOkCancel("OK");
	this->OkButton.Click.Add(this, &SettingsForm::OnOk);
	this->NameBox.Focus();
}

void SettingsForm::OnPage(Component *pSender)
{
	for(int iPage = 0; iPage < SETTINGS_PAGES; iPage++)
	{
		this->Page[iPage].SetVisible(iPage == this->Pages.SelectedIndex());
	}
}

void SettingsForm::OnOk(Component *pSender)
{
	const List<String> Output = SplitList(this->OutputBox.Text(), true);
	const List<String> Intermediate = SplitList(this->IntermediateBox.Text(), true);
	const String Extension = Output.Count() ? Files::Extension(Output[0]) : String();
	if(!this->NameBox.Text()[0] || Intermediate.Count() != 1 || Output.Count() != 1
		|| (!Extension.IsSameName(APPLICATION_EXTENSION) && !Extension.IsSameName(PROJECT_LIBRARY)))
	{
		this->Pages.SetSelectedIndex(0);
		this->Warn("The project needs a name, an output that ends in .bxe or .bxl, and a directory for the objects.");
		return;
	}
	this->pProject->Name = this->NameBox.Text();
	this->pProject->Output = Output[0];
	this->pProject->Intermediate = Intermediate[0];
	this->pProject->Arguments = this->ArgumentsBox.Text();
	this->pProject->Headers = SplitList(this->HeadersBox.Text(), true);
	this->pProject->Defines = SplitList(this->DefinesBox.Text(), false);
	this->pProject->Standard = this->StandardBox.SelectedText();
	this->pProject->eOptimize = (OPTIMIZE)this->OptimizeBox.SelectedIndex();
	this->pProject->bWarnings = this->WarningsBox.Checked();
	this->pProject->bDebug = this->DebugBox.Checked();
	this->pProject->CompilerOptions = this->CompilerBox.Text();
	this->pProject->Libraries = SplitList(this->LibrariesBox.Text(), false);
	this->pProject->LibraryDirectories = SplitList(this->DirectoriesBox.Text(), true);
	this->pProject->LinkerOptions = this->LinkerBox.Text();
	this->SetDialogResult(DIALOG_OK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Find and replace.

FindDialog::FindDialog(FINDMODE eMode, FINDSETTINGS *pSettings, TextEditor *pEditor)
	: DialogForm((eMode == FINDMODE_FIND) ? "Find" : (eMode == FINDMODE_REPLACE) ? "Replace" : "Find in Files", 460, (eMode == FINDMODE_REPLACE) ? 220 : 170)
{
	const int iWidth = 460 - 2 * MARGIN;
	this->eMode = eMode;
	this->pSettings = pSettings;
	this->pEditor = pEditor;
	this->AddLabel(this, &this->FindLabel, "Find what:", MARGIN, MARGIN);
	this->AddText(this, &this->FindBox, MARGIN, 32, iWidth, pSettings->Find.Text());
	int iTop = 68;
	if(eMode == FINDMODE_REPLACE)
	{
		this->AddLabel(this, &this->ReplaceLabel, "Replace with:", MARGIN, 62);
		this->AddText(this, &this->ReplaceBox, MARGIN, 82, iWidth, pSettings->Replace.Text());
		iTop += 50;
	}
	this->AddCheck(this, &this->CaseBox, "Match case", MARGIN, iTop, (pSettings->uFlags & FIND_CASE) != 0);
	this->AddCheck(this, &this->WordBox, "Match whole word only", MARGIN, iTop + 24, (pSettings->uFlags & FIND_WORD) != 0);
	if(eMode == FINDMODE_FIND)
	{
		this->AddCheck(this, &this->UpBox, "Up", 260, iTop, (pSettings->uFlags & FIND_UP) != 0);
	}
	else if(eMode == FINDMODE_FILES)
	{
		this->AddCheck(this, &this->UpBox, "Also in the SDK headers", 230, iTop, pSettings->bSystem);
	}

	if(eMode == FINDMODE_REPLACE)
	{
		this->AddButton(&this->OkButton, "Find next", 3);
		this->AddButton(&this->ReplaceButton, "&Replace", 2);
		this->AddButton(&this->AllButton, "Replace &all", 1);
		this->AddButton(&this->StopButton, "Close", 0);
		this->StopButton.SetDialogResult(DIALOG_CANCEL);
		this->SetAcceptButton(&this->OkButton);
		this->SetCancelButton(&this->StopButton);
		this->ReplaceButton.Click.Add(this, &FindDialog::OnReplace);
		this->AllButton.Click.Add(this, &FindDialog::OnReplaceAll);
	}
	else{
		this->AddOkCancel((eMode == FINDMODE_FIND) ? "Find next" : "Find");
	}
	this->OkButton.Click.Add(this, &FindDialog::OnOk);
	this->FindBox.SelectAll();
	this->FindBox.Focus();
}

bool FindDialog::Take(void)
{
	this->pSettings->Find = this->FindBox.Text();
	this->pSettings->uFlags = (this->CaseBox.Checked() ? FIND_CASE : 0) | (this->WordBox.Checked() ? FIND_WORD : 0)
		| ((this->eMode == FINDMODE_FIND && this->UpBox.Checked()) ? FIND_UP : 0);
	if(this->eMode == FINDMODE_REPLACE)
	{
		this->pSettings->Replace = this->ReplaceBox.Text();
	}
	if(this->eMode == FINDMODE_FILES)
	{
		this->pSettings->bSystem = this->UpBox.Checked();
	}
	return !this->pSettings->Find.IsEmpty();
}

bool FindDialog::FindNext(void)
{
	bool bWrapped;
	if(!this->pEditor->Find(this->pSettings->Find.Text(), &bWrapped, this->pSettings->uFlags))
	{
		this->Warn((String("\"") + this->pSettings->Find + "\" was not found.").Text());
		return false;
	}
	return true;
}

void FindDialog::OnOk(Component *pSender)
{
	if(!this->Take())
	{
		return;
	}
	if(this->eMode == FINDMODE_REPLACE)
	{
		(void)this->FindNext();
	}
	else{
		this->SetDialogResult(DIALOG_OK);
	}
}

//The selection if that is what was found, and then the next one.
void FindDialog::OnReplace(Component *pSender)
{
	if(!this->Take())
	{
		return;
	}
	int iLength;
	char *sSelected = this->pEditor->SelectedText(&iLength);
	const bool bFound = sSelected && ((this->pSettings->uFlags & FIND_CASE) ? this->pSettings->Find.Is(sSelected)
		: this->pSettings->Find.IsSameName(sSelected));
	free(sSelected);
	if(bFound)
	{
		this->pEditor->InsertText(this->pSettings->Replace.Text());
	}
	(void)this->FindNext();
}

void FindDialog::OnReplaceAll(Component *pSender)
{
	if(this->Take())
	{
		char sText[64];
		snprintf(sText, sizeof(sText), "Replaced: %d", this->pEditor->ReplaceAll(this->pSettings->Find.Text(), this->pSettings->Replace.Text(),
			this->pSettings->uFlags));
		MessageBox::Show(this, sText, this->Text(), MB_OK, ICON_INFORMATION);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Quick Watch.

QuickWatchForm::QuickWatchForm(const String &Expression, Debugger *pTarget, const STACKFRAME *pFrame) : DialogForm("QuickWatch", 560, 360)
{
	this->SetBorderStyle(FORMBORDER_SIZABLE);
	this->SetMinimumSize(400, 220);
	this->AddLabel(this, &this->ExpressionLabel, "Expression, also one that changes something, like iCount = 5:", MARGIN, MARGIN);
	this->AddText(this, &this->ExpressionBox, MARGIN, 34, 100, Expression.Text());
	this->Value.SetFrame(pTarget, pFrame);
	this->Value.ValueChanged.Add(this, &QuickWatchForm::OnCalculate);
	this->Add(&this->Value);
	this->AddButton(&this->CalculateButton, "&Recalculate", 2);
	this->CalculateButton.Click.Add(this, &QuickWatchForm::OnCalculate);
	this->AddButton(&this->AddWatchButton, "&Add watch", 1);
	this->AddWatchButton.Click.Add(this, &QuickWatchForm::OnAdd);
	this->AddButton(&this->StopButton, "Close", 0);
	this->StopButton.SetDialogResult(DIALOG_CANCEL);
	this->CalculateButton.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->AddWatchButton.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->StopButton.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->SetAcceptButton(&this->CalculateButton);
	this->SetCancelButton(&this->StopButton);
	this->OnResize();
	(void)this->ExpressionBox.Focus();
	this->ExpressionBox.SelectAll();
	this->Calculate();
}

void QuickWatchForm::OnResize(void)
{
	DialogForm::OnResize();
	const int iWidth = this->ClientWidth() - 2 * MARGIN;
	this->ExpressionBox.SetSize(iWidth, BOX_HEIGHT);
	this->Value.SetBounds(MARGIN, 34 + BOX_HEIGHT + MARGIN, iWidth, this->ClientHeight() - 34 - BOX_HEIGHT - BUTTON_HEIGHT - 3 * MARGIN);
}

//An expression that changes something does that only once: then it is the variable that is displayed.
void QuickWatchForm::Calculate(void)
{
	List<String> Expressions;
	const String Text = this->ExpressionBox.Text();
	if(!Text.IsEmpty())
	{
		Expressions.Add(Text);
	}
	this->Value.ShowExpressions(Expressions, false, true);
	if(this->Value.RowCount() && !this->Value.IsExpanded(0))
	{
		this->Value.Expand(0);
	}
}

void QuickWatchForm::OnAdd(Component *pSender)
{
	this->Chosen = this->ExpressionBox.Text();
	this->SetDialogResult(DIALOG_OK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
