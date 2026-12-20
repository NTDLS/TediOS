///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_WINDOW_H_
#define _API_WINDOW_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A window on the desktop of the application, see Desktop.h. The application draws all of it, the kernel only displays it and
        sends its events. Applications use the Forms library, not this.
    The object closes the window when it is destroyed, or when the process exits. Make them on the stack, with new, or as
        members, not as globals: a process runs no constructors or destructors of globals.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Window {
public:
	Window(void);
	~Window(void);

	//A new window is hidden, draw it and then display it with SetState(WINDOWSTATE_NORMAL). Closes the one it had.
	bool Create(int iX, int iY, uint uWidth, uint uHeight, const char *sTitle, uint uFlags = 0); //WINDOW_*
	void Destroy(void);
	bool IsOpen(void);
	uint Handle(void);		//For the events, 0 when closed.

	bool SetBounds(int iX, int iY, uint uWidth, uint uHeight);
	bool SetState(uint uState);	//WINDOWSTATE_*
	bool SetTitle(const char *sTitle);
	bool Activate(void);		//To the top, it gets the keys.

	//The pixels of the whole window, Width() * Height() of 0x00RRGGBB. Change them, and then display that part with Draw().
	//	The kernel uses the same memory, so another window that moves can display them before that. They move when the
	//	window gets a new size. NULL when closed.
	uint *Pixels(void) { return this->pPixels; }
	bool Draw(uint uX, uint uY, uint uWidth, uint uHeight);

	int X(void) { return this->iX; }
	int Y(void) { return this->iY; }
	uint Width(void) { return this->uWidth; }
	uint Height(void) { return this->uHeight; }

private:
	//Not copied: two objects would close the same window.
	Window(const Window &);
	Window &operator=(const Window &);

	uint uHandle; //0 when closed.
	uint *pPixels;
	int iX;
	int iY;
	uint uWidth;
	uint uHeight;
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
