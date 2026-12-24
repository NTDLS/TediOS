# LineChart

`Forms/LineChart.h`. A value that changes with the time, like how busy the CPU is. The newest value is at the right. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"

class ChartForm : public Form {
public:
	ChartForm(void)
	{
		this->SetText("LineChart");
		this->SetClientSize(300, 120);

		this->Chart.SetText("Seconds");			//At the top left.
		this->Chart.SetBounds(8, 8, 284, 104);
		this->Add(&this->Chart);

		this->Clock.SetInterval(250);
		this->Clock.Tick.Add(this, &ChartForm::OnTick);
		this->Clock.Start();
	}

private:
	void OnTick(Component *pSender) { this->Chart.AddValue(GetTickCount() / 60 % LINECHART_FULL); }

	LineChart Chart;
	Timer Clock;
};

extern "C" int ApplicationMain(void)
{
	ChartForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `AddValue(iValue)` | 0 to `LINECHART_FULL` (1000). The others move to the left. It remembers `LINECHART_VALUES` (400) |
| `LastValue()` | The newest one |
| `SetValueText(sText)` | The text at the top right. Without it, that is the last value in percent |
