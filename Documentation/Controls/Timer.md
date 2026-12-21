# Timer

`Forms/Timer.h`. Raises `Tick` every so many milliseconds while it runs, between the events of `Application::Run()`. It is a
[component](../Forms/Events.md) and not a control: it is not added to the form and can not be seen.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/sprintf.H"

class TimerForm : public Form {
public:
	TimerForm(void)
	{
		this->SetText("Timer");
		this->SetClientSize(220, 60);
		this->Time.SetLocation(16, 20);
		this->Add(&this->Time);

		this->Clock.SetInterval(1000);
		this->Clock.Tick.Add(this, &TimerForm::OnTick);
		this->Clock.Start();
		this->OnTick(NULL);			//Not only after the first second.
	}

private:
	void OnTick(Component *pSender)
	{
		SystemTime Now;
		char sText[16];
		GetTime(&Now);
		snprintf(sText, sizeof(sText), "%02d:%02d:%02d", Now.Hour, Now.Minute, Now.Second);
		this->Time.SetText(sText);
	}

	Label Time;
	Timer Clock;
};

extern "C" int ApplicationMain(void)
{
	TimerForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `SetInterval(uMilliseconds)`, `Interval()` | The time between two ticks. 1000 by default. 0 is one tick each time the events are handled and the windows are painted, as often as that can be: a game without a limit on its frames uses it, instead of waiting for 1 ms |
| `Start()`, `Stop()` | A new timer is stopped |
| `Enabled()` | It runs |
| `Tick` | Event: the time is up |

## Notes

- A `Tick` that is late is not repeated. A slow handler makes the timer slower, not busy.
- The handler runs in the thread of the form, so it can change controls.
- Timers keep running while a dialog or a menu is open, but not while another handler runs.
- `MAX_TIMER_TICKS` (64, in `Application.cpp`) is the most ticks that are handled in one go, so that timers can not keep the events
  away.
