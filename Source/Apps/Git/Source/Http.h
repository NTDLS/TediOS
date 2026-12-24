////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_HTTP_H_
#define _GIT_HTTP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A request to a web server, over http or https, for the addresses of repositories. What comes back is read in pieces: a pack can be larger
        than the memory.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "GitCommon.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define HTTP_FAILED		0xFFFFFFFFu		//From HttpRequest::Read(), after Fail().
#define URL_MAX_HOST	256
#define URL_MAX_PATH	2048
#define URL_MAX_USER	256

typedef struct _tag_Url {
	bool bSecure;
	char sHost[URL_MAX_HOST];
	uint uPort;
	char sPath[URL_MAX_PATH];		//Starts with "/".
	char sUser[URL_MAX_USER];		//"" if there is none in it.
	char sPassword[URL_MAX_USER];
} URL;

bool IsUrl(const char *sText);					//Has "://" in it, or looks like "git@host:path".
bool ParseUrl(const char *sText, URL *pOut);
void FormatUrl(const URL *pUrl, char *sOut, uint uSize);	//Without the user and the password.
bool SameServer(const URL *pFirst, const URL *pSecond);

class HttpRequest {
public:
	HttpRequest(void);
	~HttpRequest(void);

	//Sends a request, and reads the start of the answer. It is a POST with a body: pBody, and then the file sBodyFile. Each can be NULL.
	bool Start(const URL *pUrl, const char *sAuthorization, const char *sContentType, const char *sAccept, const ByteBuffer *pBody,
		const char *sBodyFile, class Progress *pShown);
	uint Status(void) const { return this->uStatus; }				//Like 200.
	const char *ContentType(void) const { return this->sType; }
	const char *Location(void) const { return this->sLocation; }	//Where it is instead, "" if it is here.

	uint Read(void *pOut, uint uMaxBytes);		//0 at the end.
	bool ReadExact(void *pOut, uint uBytes);
	bool FailStatus(const URL *pUrl);			//Fail() with what the server says that is wrong. Always false.

private:
	HttpRequest(const HttpRequest &);
	HttpRequest &operator=(const HttpRequest &);

	bool Connect(const URL *pUrl);
	bool Send(const void *pData, uint uBytes);
	uint Fill(void);
	uint ReadRaw(void *pOut, uint uMaxBytes);
	bool ReadLine(char *sOut, uint uSize);

	class TcpConnection *pConnection;
	bool bSecure;
	byte *pBuffer;
	uint uFilled;
	uint uPosition;
	uint uStatus;
	char sType[128];
	char sLocation[URL_MAX_PATH + URL_MAX_HOST + 16];
	bool bChunked;
	bool bLength;		//uLeft is known.
	bool bFirstChunk;
	bool bEnd;
	ui64 uLeft;			//Of the body, or of this chunk.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
