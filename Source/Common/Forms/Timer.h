///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TIMER_H_
#define _FORMS_TIMER_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Timer: raises Tick every Interval() milliseconds while it runs, between the events of Application::Run(). A Tick
        that is late is not repeated: a slow handler makes the timer slower, not busy. An interval of 0 raises it once each time
        the events are handled and the windows are painted, as often as that can be: for a game with no limit on its frames.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Component.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Timer : public Component {
public:
	Timer(void);
	virtual ~Timer(void);

	void SetInterval(uint uMilliseconds);	//1000 by default. 0 is as soon as the waiting events are handled and the windows are painted.
	uint Interval(void) { return this->uInterval; }
	void Start(void);
	void Stop(void);
	bool Enabled(void) { return this->bEnabled; }

	EventHandler Tick;

private:
	friend class ApplicationLoop;

	uint uInterval;
	uint uDue;			//GetTickCount() of the next Tick.
	uint uRound;		//The call of RunTimers() that raised the last Tick.
	bool bEnabled;
	Timer *pNext;
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
