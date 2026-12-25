///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_FORMSURFACE_H_
#define _API_FORMSURFACE_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A form on the desktop of the application, see Desktop.h. The application draws all of it, the kernel only displays it and
        sends its events. Applications use the Forms library, not this.
    The object closes the form when it is destroyed, or when the process exits. Make them on the stack, with new, or as
        members, not as globals: a process runs no constructors or destructors of globals.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class FormSurface {
public:
	FormSurface(void);
	~FormSurface(void);

	//A new form is hidden, draw it and then display it with SetState(FORMSTATE_NORMAL). Closes the one it had.
	bool Create(int iX, int iY, uint uWidth, uint uHeight, const char *sTitle, uint uFlags = 0); //FORM_*
	void Destroy(void);
	bool IsOpen(void);
	uint Handle(void);		//For the events, 0 when closed.

	bool SetBounds(int iX, int iY, uint uWidth, uint uHeight);
	bool SetState(uint uState);	//FORMSTATE_*
	bool SetTitle(const char *sTitle);
	bool Activate(void);		//To the top, it gets the keys.

	//The pixels of the whole form, Width() * Height() of 0x00RRGGBB. Change them, and then display that part with Draw().
	//	The kernel uses the same memory, so another form that moves can display them before that. They move when the
	//	form gets a new size. NULL when closed.
	uint *Pixels(void) { return this->pPixels; }
	bool Draw(uint uX, uint uY, uint uWidth, uint uHeight);

	int X(void) { return this->iX; }
	int Y(void) { return this->iY; }
	uint Width(void) { return this->uWidth; }
	uint Height(void) { return this->uHeight; }

private:
	//Not copied: two objects would close the same form.
	FormSurface(const FormSurface &);
	FormSurface &operator=(const FormSurface &);

	uint uHandle; //0 when closed.
	uint *pPixels;
	int iX;
	int iY;
	uint uWidth;
	uint uHeight;
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
