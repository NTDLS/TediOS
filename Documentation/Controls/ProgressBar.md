# ProgressBar

`Forms/ProgressBar.h`. Displays how far something is. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"

class ProgressForm : public Form {
public:
	ProgressForm(void)
	{
		this->SetText("ProgressBar");
		this->SetClientSize(300, 90);

		this->Progress.SetBounds(16, 16, 268, 20);
		this->Progress.SetRange(0, 50);
		this->Progress.SetShowText(true);
		this->Add(&this->Progress);

		this->Start.SetText("Start");
		this->Start.SetLocation(196, 50);
		this->Start.Click.Add(this, &ProgressForm::OnStart);
		this->Add(&this->Start);

		this->Step.SetInterval(50);
		this->Step.Tick.Add(this, &ProgressForm::OnStep);
	}

private:
	void OnStart(Component *pSender)
	{
		this->Progress.SetValue(0);
		this->Step.Start();
	}

	void OnStep(Component *pSender)
	{
		this->Progress.SetValue(this->Progress.Value() + 1);
		if(this->Progress.Value() == this->Progress.Maximum())
		{
			this->Step.Stop();
		}
	}

	ProgressBar Progress;
	Button Start;
	Timer Step;
};

extern "C" int ApplicationMain(void)
{
	ProgressForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `SetRange(iMinimum, iMaximum)` | What empty and full are. 0 and 100 by default |
| `Minimum()`, `Maximum()` | The range |
| `SetValue(iValue)`, `Value()` | How far it is. Kept inside the range |
| `SetShowText(bShow)` | Writes the percentage in the middle. `false` by default |

## During long work

Nothing is drawn while a handler runs. In a loop that takes long, call `Application::Update()` after `SetValue()`:

```cpp
for(int iFile = 0; iFile < iCount; iFile++)
{
	CopyOne(iFile);
	this->Progress.SetValue(iFile + 1);
	Application::Update();		//Draws it now. Input still waits.
}
```

## Defaults

20 pixels high, not a tab stop.

## Constants

Private, in `ProgressBar.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `COLOR_PROGRESS` | `RGB(6, 176, 37)` | The green of the bar |
