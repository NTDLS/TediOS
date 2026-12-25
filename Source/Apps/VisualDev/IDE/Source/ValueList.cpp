////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_VALUELIST_CPP_
#define _VISUALDEV_VALUELIST_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ValueList, see ValueList.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "ValueList.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLUMN_NAME		0
#define COLUMN_VALUE	1
#define COLUMN_TYPE		2

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ValueList::ValueList(void)
{
	this->pTarget = NULL;
	this->pFrame = NULL;
	this->pBefore = new StringSet();
	this->pOpen = new StringSet();
	this->bFilling = false;
	this->AddColumn("Name", 130);
	this->AddColumn("Value", 0);
	this->AddColumn("Type", 110);
	this->SetEditable(COLUMN_VALUE, true);
	this->RowToggled.Add(this, &ValueList::OnToggled);
	this->CellEdited.Add(this, &ValueList::OnEdited);
}

ValueList::~ValueList(void)
{
	this->ClearRows();
	delete this->pBefore;
	delete this->pOpen;
}

void ValueList::ClearRows(void)
{
	for(int iRow = 0; iRow < this->RowCount(); iRow++)
	{
		delete (DEBUGVALUE *)this->RowTag(iRow);
	}
	this->Clear();
}

//A member and its base class can have the same expression.
String ValueList::KeyOf(const DEBUGVALUE &Value)
{
	return Value.Expression + "\n" + Value.Name;
}

void ValueList::SetFrame(Debugger *pTarget, const STACKFRAME *pFrame)
{
	this->pTarget = pTarget;
	this->pFrame = pFrame;
	this->SetEnabled(pFrame != NULL);
}

void ValueList::Forget(void)
{
	this->ClearRows();
	delete this->pBefore;
	delete this->pOpen;
	this->pBefore = new StringSet();
	this->pOpen = new StringSet();
	this->Texts.Clear();
	this->Function = "";
}

void ValueList::Remember(void)
{
	if(!this->RowCount())
	{
		return;
	}
	delete this->pBefore;
	delete this->pOpen;
	this->pBefore = new StringSet();
	this->pOpen = new StringSet();
	this->Texts.Clear();
	for(int iRow = 0; iRow < this->RowCount(); iRow++)
	{
		const DEBUGVALUE *pValue = (const DEBUGVALUE *)this->RowTag(iRow);
		if(pValue)
		{
			const String Key = KeyOf(*pValue);
			if(this->pBefore->Add(Key.Text(), this->Texts.Count()))
			{
				this->Texts.Add(String(this->Cell(iRow, COLUMN_VALUE)));
			}
			if(this->IsExpanded(iRow))
			{
				(void)this->pOpen->Add(Key.Text());
			}
		}
	}
}

int ValueList::AddValue(int iBefore, int iLevel, const DEBUGVALUE &Value)
{
	ValueReader Reader(this->pTarget, this->pFrame);
	const String Text = !Value.Error.IsEmpty() ? Value.Error : Reader.Format(Value);
	const int iRow = this->InsertRow(iBefore, iLevel, new DEBUGVALUE(Value));
	this->SetCell(iRow, COLUMN_NAME, Value.Name.Text());
	this->SetCell(iRow, COLUMN_VALUE, Text.Text());
	this->SetCell(iRow, COLUMN_TYPE, Value.TypeName.Text());
	this->SetExpandable(iRow, Value.Error.IsEmpty() && Reader.HasChildren(Value));
	const uint *pBefore = this->pBefore->Find(KeyOf(Value).Text());
	if(pBefore && !this->Texts[*pBefore].Is(Text.Text()))
	{
		this->SetMarked(iRow, COLUMN_VALUE);
	}
	return iRow;
}

void ValueList::ShowAgain(int iRow)
{
	const DEBUGVALUE *pValue = (const DEBUGVALUE *)this->RowTag(iRow);
	if(pValue && this->pOpen->Has(KeyOf(*pValue).Text()))
	{
		this->Expand(iRow);
	}
}

void ValueList::Fill(const List<DEBUGVALUE> &Values)
{
	const int iTop = this->TopRow();
	const int iSelected = this->SelectedRow();
	this->bFilling = true;
	this->ClearRows();
	for(uint uValue = 0; uValue < Values.Count(); uValue++)
	{
		this->ShowAgain(this->AddValue(this->RowCount(), 0, Values[uValue]));
	}
	this->bFilling = false;
	this->SetSelectedRow(iSelected);
	this->SetTopRow(iTop);
}

void ValueList::ShowLocals(void)
{
	if(!this->pFrame)
	{
		return;
	}
	if(this->Function.Is(this->pFrame->Function.Text()))
	{
		this->Remember();
	}
	else{
		this->Forget(); //Other variables, some with the same names.
		this->Function = this->pFrame->Function;
	}
	ValueReader Reader(this->pTarget, this->pFrame);
	this->Fill(Reader.Locals());
}

void ValueList::ShowExpressions(const List<String> &Expressions, bool bEmpty, bool bChange)
{
	this->Remember();
	List<DEBUGVALUE> Values;
	for(uint uExpression = 0; uExpression < Expressions.Count() && this->pFrame; uExpression++)
	{
		DEBUGVALUE Value;
		ValueReader Reader(this->pTarget, this->pFrame);
		if(!Reader.Evaluate(Expressions[uExpression].Text(), bChange, &Value))
		{
			Value.TypeName = "";
		}
		Value.Name = Value.Expression = Expressions[uExpression];
		Values.Add(Value);
	}
	this->Fill(Values);
	for(uint uExpression = 0; uExpression < Expressions.Count() && !this->pFrame; uExpression++)
	{
		this->SetCell(this->InsertRow(this->RowCount(), 0, NULL), COLUMN_NAME, Expressions[uExpression].Text());
	}
	if(bEmpty)
	{
		(void)this->InsertRow(this->RowCount(), 0, NULL);
	}
}

String ValueList::SelectedExpression(void)
{
	const DEBUGVALUE *pValue = (const DEBUGVALUE *)this->RowTag(this->SelectedRow());
	return (pValue && !pValue->bStatement) ? pValue->Expression : String();
}

bool ValueList::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_DELETE && !pKey->uModifiers && this->SelectedRow() >= 0 && !this->RemovePressed.IsEmpty())
	{
		this->RemovePressed.Raise(this);
		return true;
	}
	return TreeList::OnKeyDown(pKey);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ValueList::OnToggled(Component *pSender)
{
	const int iRow = this->ToggledRow();
	if(!this->IsExpanded(iRow))
	{
		for(int iBelow = iRow + 1; iBelow <= iRow + this->RowsBelow(iRow); iBelow++)
		{
			delete (DEBUGVALUE *)this->RowTag(iBelow);
		}
		return;
	}
	const DEBUGVALUE *pValue = (const DEBUGVALUE *)this->RowTag(iRow);
	if(!pValue || !this->pFrame)
	{
		return;
	}
	if(!this->bFilling)
	{
		this->Remember(); //Before there are new rows. What is below it was not displayed, so it is not red.
	}
	ValueReader Reader(this->pTarget, this->pFrame);
	const List<DEBUGVALUE> Values = Reader.Children(*pValue);
	int iNext = iRow + 1;
	const int iLevel = this->RowLevel(iRow) + 1;
	for(uint uValue = 0; uValue < Values.Count(); uValue++)
	{
		const int iChild = this->AddValue(iNext, iLevel, Values[uValue]);
		if(this->bFilling)
		{
			this->ShowAgain(iChild);
		}
		iNext = iChild + 1 + this->RowsBelow(iChild);
	}
}

void ValueList::OnEdited(Component *pSender)
{
	if(this->EditedColumn() != COLUMN_VALUE)
	{
		this->NameChanged.Raise(this);
		return;
	}
	const DEBUGVALUE *pValue = (const DEBUGVALUE *)this->RowTag(this->EditedRow());
	if(!pValue || !this->pFrame || pValue->Expression.IsEmpty())
	{
		return;
	}
	DEBUGVALUE Value;
	ValueReader Reader(this->pTarget, this->pFrame);
	if(!Reader.Evaluate((pValue->Expression + " = " + this->EditedText()).Text(), true, &Value))
	{
		this->SetCell(this->EditedRow(), COLUMN_VALUE, Value.Error.Text());
		return;
	}
	this->ValueChanged.Raise(this);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
