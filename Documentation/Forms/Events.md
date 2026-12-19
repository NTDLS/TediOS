# Events: Component and EventHandler

`Forms/Component.h`. Controls, timers, menus and menu items are all a `Component`, and raise events through `EventHandler` members like
`Click`, `TextChanged` and `Tick`.

## Handling an event

A handler is a method or a function that takes the sender:

```cpp
class MainForm : public Form {
public:
	MainForm(void)
	{
		this->OkButton.SetText("OK");
		this->OkButton.Click.Add(this, &MainForm::OnOk);	//A method.
		this->Clock.Tick.Add(UpdateClock);					//A function.
		this->Add(&this->OkButton);
	}

private:
	void OnOk(Component *pSender) { this->Close(); }

	Button OkButton;
	Timer Clock;
};
```

with, before the class:

```cpp
static void UpdateClock(Component *pSender)
{
	((Timer *)pSender)->Stop();
}
```

- Any number of handlers can be added. They are called in the order they were added.
- There are no arguments. The sender is the object that raised the event, and is asked for the rest: `List.SelectedIndex()`,
  `Tree.ExpandingNode()`.
- One handler can be used for several controls. `pSender` is then the one that raised it: compare it, like
  `if(pSender == &this->OkButton)`, or cast it and use its `Tag()`.
- `pSender` can be cast to the class that it is: `(Button *)pSender`.
- A handler can be called without an event: `this->OnOk(NULL)`, if it does not use the sender.

## EventHandler

| Member | What it does |
|---|---|
| `Add(pObject, &Class::Method)` | Calls a method: `void Method(Component *pSender)` |
| `Add(pFunction)` | Calls a function, or a static method |
| `RemoveAll(pObject)` | Removes every method of this object |
| `Clear()` | Removes all handlers |
| `IsEmpty()` | There is no handler |
| `Raise(pSender)` | Calls them all |

An object whose method handles an event of something that lives longer has to call `RemoveAll(this)` in its destructor. For a form and
its own controls this is not needed.

## An event of your own

A public `EventHandler` member, raised when it happens:

```cpp
class Thermometer : public Control {
public:
	Thermometer(void) { this->iDegrees = 20; }

	void SetDegrees(int iDegrees)
	{
		if(iDegrees != this->iDegrees)
		{
			this->iDegrees = iDegrees;
			this->Invalidate();
			this->DegreesChanged.Raise(this);
		}
	}

	int Degrees(void) { return this->iDegrees; }

	EventHandler DegreesChanged;

private:
	int iDegrees;
};
```

Raise it last: a handler can change the object again.

## Do not delete the sender

A handler must not delete the object that raised the event, nor the form that it is on. The library still uses them after the handler
returns. Close a form with `Close()`, and delete it after `ShowDialog()` or `Application::Run()` has returned.

## Component

`Component` has no members of its own. It is the type of the sender, and it can not be copied: controls and events belong to one object.
