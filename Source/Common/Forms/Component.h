////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_COMPONENT_H_
#define _FORMS_COMPONENT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Component: what controls, timers and menu items have in common, the sender of their events.
    EventHandler: an event, like Click. Any number of functions can handle it:

        this->OkButton.Click.Add(this, &MainForm::OnOk);	//void MainForm::OnOk(Component *pSender)
        this->Clock.Tick.Add(UpdateClock);					//void UpdateClock(Component *pSender)

    Do not delete the sender in its own event: close a form with Close(), and delete it after Application::Run().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Component {
public:
	Component(void) {}
	virtual ~Component(void) {}

private:
	//Not copied: events and windows belong to one object.
	Component(const Component &);
	Component &operator=(const Component &);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class EventHandler {
public:
	EventHandler(void);
	~EventHandler(void);

	template <class TObject> void Add(TObject *pObject, void (TObject::*pMethod)(Component *pSender))
	{
		this->Append(new MethodTarget<TObject>(pObject, pMethod));
	}
	void Add(void (*pFunction)(Component *pSender));

	void RemoveAll(const void *pObject);	//Every method of this object.
	void Clear(void);
	bool IsEmpty(void) { return this->pFirst == NULL; }

	void Raise(Component *pSender);			//Calls them all, in the order they were added.

private:
	class Target {
	public:
		Target(void) { this->pNext = NULL; }
		virtual ~Target(void) {}
		virtual void Invoke(Component *pSender) = 0;
		virtual const void *Object(void) = 0;
		Target *pNext;
	};

	template <class TObject> class MethodTarget : public Target {
	public:
		MethodTarget(TObject *pObject, void (TObject::*pMethod)(Component *))
		{
			this->pObject = pObject;
			this->pMethod = pMethod;
		}
		virtual void Invoke(Component *pSender) { (this->pObject->*this->pMethod)(pSender); }
		virtual const void *Object(void) { return this->pObject; }
	private:
		TObject *pObject;
		void (TObject::*pMethod)(Component *);
	};

	class FunctionTarget : public Target {
	public:
		FunctionTarget(void (*pFunction)(Component *)) { this->pFunction = pFunction; }
		virtual void Invoke(Component *pSender) { this->pFunction(pSender); }
		virtual const void *Object(void) { return NULL; }
	private:
		void (*pFunction)(Component *);
	};

	void Append(Target *pTarget);

	EventHandler(const EventHandler &);
	EventHandler &operator=(const EventHandler &);

	Target *pFirst;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
