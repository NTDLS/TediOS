////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_LOGINSCREEN_H_
#define _RDPSERV_LOGINSCREEN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Asks for the password in the picture of the client, when it did not send one, or a wrong one. It is not a window of the desktop: only
        this client sees it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/ServiceLogin/ServicePassword.h"
#include "RdpInput.h"
#include "Surface.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class LoginScreen {
public:
	LoginScreen(void);
	~LoginScreen(void);

	void Draw(Surface *pSurface, const Font *pFont, const Font *pLargeFont) const;
	bool Handle(const INPUTEVENT *pEvent, const Surface *pSurface);	//True when the user is done. Draw it again after each event.

	const char *Password(void) const { return this->sPassword; }
	void SetMessage(const char *sText, bool bIsError);	//A text that stays. Also clears the password if it is an error.

private:
	void Place(const Surface *pSurface, int *pX, int *pY) const;

	char sPassword[SERVICE_MAX_PASSWORD + 1];
	uint uLength;
	const char *sMessage;
	bool bError;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
