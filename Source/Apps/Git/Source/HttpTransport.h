////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_HTTPTRANSPORT_H_
#define _GIT_HTTPTRANSPORT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A server like GitHub, see Transport.h. Everything is in packets: 4 hexadecimal digits with the length, and then so many bytes. "0000" ends
        a list.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Transport.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class HttpTransport : public Transport {
public:
	HttpTransport(Repository *pOurs, const URL *pUrl);
	virtual bool Connect(bool bPush, RefList *pOut, char *sHead);
	virtual bool Fetch(const PodList<OBJECTID> *pWanted, const PodList<OBJECTID> *pHave, uint uDepth, IdTable *pShallow, const char *sPackPath);
	virtual bool Push(PodList<REFCHANGE> *pChanges, PackWriter *pPack);

private:
	bool AskUser(void);
	void SetAuthorization(void);
	void SaveUser(void);
	bool LoadUser(void);
	bool HasFeature(const char *sName) const;
	bool ReadPacket(HttpRequest *pRequest, ByteBuffer *pOut, bool *pEnd);
	void ShowMessage(const byte *pText, uint uBytes);
	bool ReadReport(ByteBuffer *pReport, PodList<REFCHANGE> *pChanges);

	Repository *pRepository;
	URL Url;					//Of the repository, after redirections.
	const char *sService;		//"git-upload-pack" or "git-receive-pack".
	char sAuthorization[1024];
	bool bAsked;				//The user typed the password.
	ByteBuffer Features;		//What the server can do, with spaces between.
	IdTable ServerShallow;		//Commits whose parents the server itself does not have.
	ByteBuffer Message;			//The line that the server is sending for the user.
	uint uMessageTime;
	uint uMessageLength;		//Of what is on the screen in this line.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
