////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_HTTPTRANSPORT_CPP_
#define _GIT_HTTPTRANSPORT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The class of HttpTransport.h: the "smart" protocol of Git, version 0.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "HttpTransport.h"
#include "../../../Common/Base64.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_PACKET			65520
#define MAX_REDIRECTS		5
#define MAX_ATTEMPTS		3			//For the password.
#define BAND_DATA			1
#define BAND_MESSAGE		2
#define BAND_ERROR			3
#define MESSAGE_WIDTH		68			//Of a message that the next one replaces.
#define MESSAGE_INTERVAL	150
#define INFINITE_DEPTH		0x7FFFFFFF	//What Git itself uses for --unshallow.

static URL gKnown;		//The last user and password that a server took, as some commands connect twice.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void AddPacket(ByteBuffer *pOut, const char *sFormat, ...)
{
	char sText[1024];
	va_list args;
	va_start(args, sFormat);
	vsnprintf(sText, sizeof(sText), sFormat, args);
	va_end(args);
	pOut->AddFormat("%04x", strlen(sText) + 4);
	pOut->AddText(sText);
}

static int HexDigits(const byte *pFrom)
{
	int iValue = 0;
	for(uint uDigit = 0; uDigit < 4; uDigit++)
	{
		const char c = ToLower((char)pFrom[uDigit]);
		const int iDigit = isdigit(c) ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
		if(iDigit < 0)
		{
			return -1;
		}
		iValue = iValue * 16 + iDigit;
	}
	return iValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

HttpTransport::HttpTransport(Repository *pOurs, const URL *pUrl)
{
	this->pRepository = pOurs;
	this->Url = *pUrl;
	uint uLength = strlen(this->Url.sPath);
	while(uLength && this->Url.sPath[uLength - 1] == '/')
	{
		this->Url.sPath[--uLength] = '\0';
	}
	this->sService = "";
	this->sAuthorization[0] = '\0';
	this->bAsked = false;
	this->uMessageTime = 0;
	this->uMessageLength = 0;
}

void HttpTransport::SetAuthorization(void)
{
	char sBoth[URL_MAX_USER * 2 + 2], sText[BASE64_SIZE(sizeof(sBoth))];
	snprintf(sBoth, sizeof(sBoth), "%s:%s", this->Url.sUser, this->Url.sPassword);
	ToBase64(sBoth, strlen(sBoth), sText);
	snprintf(this->sAuthorization, sizeof(this->sAuthorization), "Basic %s", sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads a line without displaying it.
static bool ReadSecret(char *sOut, uint uSize)
{
	uint uLength = 0;
	while(true)
	{
		KEYPRESS Key;
		if(Keyboard::KillCommand())
		{
			return false;
		}
		if(!Keyboard::TryGetKey(&Key) || !Key.cCharacter)
		{
			Sleep(20);
			continue;
		}
		const char c = (char)Key.cCharacter;
		if(c == '\r' || c == '\n')
		{
			sOut[uLength] = '\0';
			return true;
		}
		if(c == '\b')
		{
			uLength -= uLength ? 1 : 0;
		}
		else if((byte)c >= ' ' && uLength + 1 < uSize)
		{
			sOut[uLength++] = c;
		}
	}
}

bool HttpTransport::AskUser(void)
{
	int iLength = 0;
	if(!this->Url.bSecure)
	{
		printf("Careful: this address is http://, so anybody on the way can read the password.\n");
	}
	printf("User for %s: ", this->Url.sHost);
	if(!Keyboard::GetText(this->Url.sUser, URL_MAX_USER, &iLength))
	{
		return Cancelled() ? false : Fail("Cancelled.");
	}
	printf("\n");
	if(!this->Url.sUser[0])
	{
		return Fail("Without a user the server does not allow this. The repository may also not exist.");
	}
	printf("Password or token: ");
	const bool bOk = ReadSecret(this->Url.sPassword, URL_MAX_USER);
	printf("\n");
	if(!bOk)
	{
		return Cancelled() ? false : Fail("Cancelled.");
	}
	this->bAsked = true;
	this->SetAuthorization();
	return true;
}

//The file is like that of "credential.helper store" on other systems: a line "https://user:password@host" for each server.
static bool CredentialPath(Repository *pRepository, char *sOut)
{
	AppSettings::GetPath("Git", "credentials", sOut);
	return strcmpi(pRepository->Config.Get("credential.helper", ""), "store") == 0;
}

static void AddEncoded(ByteBuffer *pOut, const char *sText)
{
	for(; *sText; sText++)
	{
		if(isdigit(*sText) || IsLower(ToLower(*sText)) || IndexOf("-_.~", *sText) >= 0)
		{
			pOut->AddByte((byte)*sText);
		}
		else{
			pOut->AddFormat("%%%02X", (uint)(byte)*sText);
		}
	}
}

//Finds the line of this server, and copies all others to pOthers.
static bool FindCredential(const char *sPath, const URL *pServer, URL *pFound, ByteBuffer *pOthers)
{
	ByteBuffer Text;
	bool bFound = false;
	if(!FileExists(sPath) || !ReadFile(sPath, &Text))
	{
		return false;
	}
	for(const char *sLine = Text.Text(); *sLine; )
	{
		uint uLength = 0;
		while(sLine[uLength] && sLine[uLength] != '\n' && sLine[uLength] != '\r')
		{
			uLength++;
		}
		char *sCopy = CopyOf(sLine, uLength);
		URL Line;
		if(uLength && ParseUrl(sCopy, &Line) && SameServer(&Line, pServer))
		{
			*pFound = Line;
			bFound = true;
		}
		else if(uLength)
		{
			pOthers->AddText(sCopy);
			pOthers->AddByte('\n');
		}
		free(sCopy);
		sLine += uLength;
		while(*sLine == '\r' || *sLine == '\n')
		{
			sLine++;
		}
	}
	return bFound;
}

bool HttpTransport::LoadUser(void)
{
	char sPath[APPLICATION_MAX_PATH];
	URL Found;
	ByteBuffer Others;
	if(gKnown.sUser[0] && SameServer(&gKnown, &this->Url))
	{
		Found = gKnown;
	}
	else if(!CredentialPath(this->pRepository, sPath) || !FindCredential(sPath, &this->Url, &Found, &Others) || !Found.sUser[0])
	{
		return false;
	}
	strcpy(this->Url.sUser, Found.sUser);
	strcpy(this->Url.sPassword, Found.sPassword);
	this->SetAuthorization();
	return true;
}

//After the server took what the user typed.
void HttpTransport::SaveUser(void)
{
	char sPath[APPLICATION_MAX_PATH], sServer[URL_MAX_HOST + 32];
	URL Found, Server;
	ByteBuffer Text;
	if(this->sAuthorization[0])
	{
		gKnown = this->Url;
	}
	if(!this->bAsked || !CredentialPath(this->pRepository, sPath))
	{
		return;
	}
	this->bAsked = false;
	FindCredential(sPath, &this->Url, &Found, &Text);
	Server = this->Url;
	Server.sPath[0] = '\0';
	FormatUrl(&Server, sServer, sizeof(sServer));
	const uint uScheme = this->Url.bSecure ? 8 : 7;
	Text.Add(sServer, uScheme);
	AddEncoded(&Text, this->Url.sUser);
	Text.AddByte(':');
	AddEncoded(&Text, this->Url.sPassword);
	Text.AddByte('@');
	Text.AddText(sServer + uScheme);
	Text.AddByte('\n');
	if(!MakeDirectoriesFor(sPath) || !SaveFile(sPath, Text.Data(), Text.Size()))
	{
		printf("The password was not saved: %s\n", FailText());
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The next packet. *pEnd: it is the end of a list instead. False after an error, also one that the server sends.
bool HttpTransport::ReadPacket(HttpRequest *pRequest, ByteBuffer *pOut, bool *pEnd)
{
	byte uLength[4];
	pOut->SetSize(0);
	*pEnd = false;
	if(!pRequest->ReadExact(uLength, sizeof(uLength)))
	{
		return false;
	}
	const int iLength = HexDigits(uLength);
	if(iLength == 0)
	{
		*pEnd = true;
		return true;
	}
	if(iLength < 4 || iLength > MAX_PACKET)
	{
		return Fail("The answer of the server is not valid.");
	}
	pOut->SetSize((size_t)iLength - 4);
	if(!pRequest->ReadExact(pOut->Data(), (uint)iLength - 4))
	{
		return false;
	}
	if(strncmp(pOut->Text(), "ERR ", 4) == 0)
	{
		return Fail("The server says: %s", pOut->Text() + 4);
	}
	return true;
}

bool HttpTransport::HasFeature(const char *sName) const
{
	const uint uLength = strlen(sName);
	const char *sAt = this->Features.Text();
	while(*sAt)
	{
		while(*sAt == ' ')
		{
			sAt++;
		}
		if(strncmp(sAt, sName, uLength) == 0 && (!sAt[uLength] || sAt[uLength] == ' ' || sAt[uLength] == '=' || sAt[uLength] == '\n'))
		{
			return true;
		}
		while(*sAt && *sAt != ' ')
		{
			sAt++;
		}
	}
	return false;
}

//Asks for the list of refs. Goes where the server sends it, and asks the user for a password if it needs one.
bool HttpTransport::Connect(bool bPush, RefList *pOut, char *sHead)
{
	char sSuffix[64], sBase[URL_MAX_PATH];
	uint uRedirects = 0;
	uint uAttempts = 0;
	bool bSaved = false;
	this->sService = bPush ? "git-receive-pack" : "git-upload-pack";
	snprintf(sSuffix, sizeof(sSuffix), "/info/refs?service=%s", this->sService);
	if(this->Url.sUser[0] && !this->sAuthorization[0])
	{
		this->SetAuthorization();
	}
	sHead[0] = '\0';
	while(true)
	{
		HttpRequest Request;
		URL Full = this->Url;
		strcpy(sBase, this->Url.sPath);
		if((uint)snprintf(Full.sPath, sizeof(Full.sPath), "%s%s", sBase, sSuffix) >= sizeof(Full.sPath))
		{
			return Fail("This address is not valid.");
		}
		if(!Request.Start(&Full, this->sAuthorization, NULL, "*/*", NULL, NULL, NULL))
		{
			return false;
		}
		const uint uStatus = Request.Status();
		if(uStatus == 401 && uAttempts < MAX_ATTEMPTS)
		{
			uAttempts++;
			if(!bSaved && this->LoadUser())
			{
				bSaved = true;
				continue;
			}
			if(this->sAuthorization[0])
			{
				printf("The server does not accept this user or password.\n");
			}
			if(!this->AskUser())
			{
				return false;
			}
			continue;
		}
		if(uStatus >= 300 && uStatus < 400 && Request.Location()[0])
		{
			URL Next;
			char sNext[URL_MAX_PATH + URL_MAX_HOST + 32];
			if(++uRedirects > MAX_REDIRECTS)
			{
				return Fail("The server sends us in a circle.");
			}
			if(Request.Location()[0] == '/')
			{
				Next = Full;
				snprintf(Next.sPath, sizeof(Next.sPath), "%s", Request.Location());
			}
			else if(!ParseUrl(Request.Location(), &Next))
			{
				return false;
			}
			const uint uNext = strlen(Next.sPath);
			const uint uSuffix = strlen(sSuffix);
			if((this->Url.bSecure && !Next.bSecure) || uNext < uSuffix || strcmp(Next.sPath + uNext - uSuffix, sSuffix) != 0)
			{
				return Fail("The server sends us to an address that Git does not follow: %s", Request.Location());
			}
			Next.sPath[uNext - uSuffix] = '\0';
			if(SameServer(&Next, &this->Url))
			{
				strcpy(Next.sUser, this->Url.sUser);
				strcpy(Next.sPassword, this->Url.sPassword);
			}
			else{
				this->sAuthorization[0] = '\0';		//The password is not for another server.
			}
			this->Url = Next;
			if(!this->bQuiet)
			{
				FormatUrl(&this->Url, sNext, sizeof(sNext));
				printf("Redirected to %s\n", sNext);
			}
			continue;
		}
		if(uStatus != 200)
		{
			return Request.FailStatus(&this->Url);
		}
		this->SaveUser();

		char sType[96];
		ByteBuffer Line;
		bool bEnd;
		snprintf(sType, sizeof(sType), "application/x-%s-advertisement", this->sService);
		if(strnicmp(Request.ContentType(), sType, strlen(sType)) != 0)
		{
			return Fail("There is no Git repository at this address.");
		}
		if(!this->ReadPacket(&Request, &Line, &bEnd))
		{
			return false;
		}
		if(!bEnd && strncmp(Line.Text(), "# service=", 10) == 0 && (!this->ReadPacket(&Request, &Line, &bEnd) || !bEnd || !this->ReadPacket(&Request, &Line, &bEnd)))
		{
			return Fail("The answer of the server is not valid.");
		}
		for(bool bFirst = true; !bEnd; bFirst = false)
		{
			//"id name", and in the first line a 0 and what the server can do.
			const char *sLine = Line.Text();
			OBJECTID Id;
			if(bFirst)
			{
				const uint uName = strlen(sLine);
				this->Features.Clear();
				this->Features.AddText(uName < Line.Size() ? sLine + uName + 1 : "");
				if(this->Features.Size() && this->Features.Text()[this->Features.Size() - 1] == '\n')
				{
					this->Features.SetSize(this->Features.Size() - 1);
				}
			}
			char *sName = CopyOf(strlen(sLine) > ID_BYTES * 2 ? sLine + ID_BYTES * 2 + 1 : "");
			RTrim(sName);
			if(strncmp(sLine, "shallow ", 8) == 0 && ParseId(sLine + 8, &Id))
			{
				this->ServerShallow.Add(&Id);
			}
			else if(!ParseId(sLine, &Id))
			{
				free(sName);
				return Fail("The answer of the server is not valid.");
			}
			else{
				const uint uName = strlen(sName);
				if(uName > 3 && strcmp(sName + uName - 3, "^{}") == 0)
				{
					//The commit of the tag before it. An empty repository has "capabilities^{}" instead of any ref.
					sName[uName - 3] = '\0';
					if(pOut->Count() && strcmp((*pOut)[pOut->Count() - 1].sName, sName) == 0)
					{
						(*pOut)[pOut->Count() - 1].bPeeled = true;
						(*pOut)[pOut->Count() - 1].Peeled = Id;
					}
				}
				else if(strcmp(sName, "HEAD") == 0 || (strncmp(sName, "refs/", 5) == 0 && RefStore::IsValidName(sName)))
				{
					pOut->Add(sName, &Id);
				}
			}
			free(sName);
			if(!this->ReadPacket(&Request, &Line, &bEnd))
			{
				return false;
			}
		}
		const int iHead = InStr("symref=HEAD:", this->Features.Text());
		if(iHead >= 0)
		{
			const char *sFrom = this->Features.Text() + iHead + 12;
			uint uLength = 0;
			while(sFrom[uLength] && sFrom[uLength] != ' ' && uLength < REF_MAX_NAME - 1)
			{
				sHead[uLength] = sFrom[uLength];
				uLength++;
			}
			sHead[uLength] = '\0';
			if(!RefStore::IsValidName(sHead))
			{
				sHead[0] = '\0';
			}
		}
		return true;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Displays what the server has to say. Lines that end with "\r" replace each other.
void HttpTransport::ShowMessage(const byte *pText, uint uBytes)
{
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		const char c = (char)pText[uByte];
		if(c != '\r' && c != '\n')
		{
			this->Message.AddByte((byte)c);
			continue;
		}
		const uint uNow = GetTickCount();
		uint uLength = (uint)this->Message.Size();
		if(!this->bQuiet && (c == '\n' || uNow - this->uMessageTime >= MESSAGE_INTERVAL))
		{
			this->uMessageTime = uNow;
			uLength = (c == '\r' && uLength > MESSAGE_WIDTH) ? MESSAGE_WIDTH : uLength;
			if(uLength || this->uMessageLength)
			{
				printf("\rremote: ");
				Output::PrintText(this->Message.Text(), uLength);
				for(uint uSpace = uLength; uSpace < this->uMessageLength; uSpace++)
				{
					printf(" ");
				}
				printf(c == '\n' ? "\n" : "\r");
			}
			this->uMessageLength = (c == '\n') ? 0 : uLength;
		}
		this->Message.SetSize(0);
	}
}

bool HttpTransport::Fetch(const PodList<OBJECTID> *pWanted, const PodList<OBJECTID> *pHave, uint uDepth, IdTable *pShallow, const char *sPackPath)
{
	ByteBuffer Body, Line;
	char sId[ID_TEXT_SIZE];
	OBJECTID Id;
	bool bEnd;
	const bool bBands = this->HasFeature("side-band-64k");
	for(uint uWant = 0; uWant < pWanted->Count(); uWant++)
	{
		AddPacket(&Body, "want %s%s%s%s%s%s\n", FormatId(&(*pWanted)[uWant], sId), (uWant || !bBands) ? "" : " side-band-64k",
			(uWant || !this->HasFeature("ofs-delta")) ? "" : " ofs-delta", (uWant || !this->HasFeature("include-tag")) ? "" : " include-tag",
			(uWant || !this->HasFeature("shallow")) ? "" : " shallow", (uWant || !this->HasFeature("agent")) ? "" : " agent=" GIT_AGENT);
	}
	if((uDepth || pShallow->Count()) && !this->HasFeature("shallow"))
	{
		return Fail("This server does not support --depth.");
	}
	for(uint uShallow = 0; uShallow < pShallow->Count(); uShallow++)
	{
		AddPacket(&Body, "shallow %s\n", FormatId((*pShallow)[uShallow], sId));
	}
	if(uDepth)
	{
		AddPacket(&Body, "deepen %u\n", uDepth < INFINITE_DEPTH ? uDepth : INFINITE_DEPTH);
	}
	Body.AddText("0000");
	for(uint uHave = 0; uHave < pHave->Count(); uHave++)
	{
		AddPacket(&Body, "have %s\n", FormatId(&(*pHave)[uHave], sId));
	}
	AddPacket(&Body, "done\n");

	HttpRequest Request;
	URL Full = this->Url;
	if((uint)snprintf(Full.sPath, sizeof(Full.sPath), "%s/git-upload-pack", this->Url.sPath) >= sizeof(Full.sPath))
	{
		return Fail("This address is not valid.");
	}
	if(!Request.Start(&Full, this->sAuthorization, "application/x-git-upload-pack-request", "application/x-git-upload-pack-result", &Body, NULL, NULL))
	{
		return false;
	}
	if(Request.Status() != 200)
	{
		return Request.FailStatus(&this->Url);
	}

	//Which commits have no parents here, only after "deepen".
	IdTable Shallow, Deepened;
	for(uint uIndex = 0; uIndex < this->ServerShallow.Count(); uIndex++)
	{
		Shallow.Add(this->ServerShallow[uIndex]);
	}
	bEnd = !uDepth;
	while(!bEnd)
	{
		if(!this->ReadPacket(&Request, &Line, &bEnd))
		{
			return false;
		}
		if(strncmp(Line.Text(), "shallow ", 8) == 0 && ParseId(Line.Text() + 8, &Id))
		{
			Shallow.Add(&Id);
		}
		else if(strncmp(Line.Text(), "unshallow ", 10) == 0 && ParseId(Line.Text() + 10, &Id))
		{
			Deepened.Add(&Id);
		}
	}
	for(uint uIndex = 0; uIndex < pShallow->Count(); uIndex++)
	{
		if(!Deepened.Has((*pShallow)[uIndex]))
		{
			Shallow.Add((*pShallow)[uIndex]);
		}
	}

	//"NAK", or "ACK" with a commit that both have.
	if(!this->ReadPacket(&Request, &Line, &bEnd))
	{
		return false;
	}
	if(strncmp(Line.Text(), "NAK", 3) != 0 && strncmp(Line.Text(), "ACK", 3) != 0)
	{
		return Fail("The answer of the server is not valid.");
	}

	File Pack;
	Progress Shown;
	ui64 uTotal = 0;
	if(!MakeDirectoriesFor(sPackPath))
	{
		return false;
	}
	if(!Pack.Open(sPackPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return FailFile("Could not write", sPackPath);
	}
	Shown.SetQuiet(this->bQuiet);
	Shown.Start("Receiving");
	while(true)
	{
		const byte *pData;
		uint uBytes;
		if(bBands)
		{
			if(!this->ReadPacket(&Request, &Line, &bEnd))
			{
				return false;
			}
			if(bEnd)
			{
				break;
			}
			if(!Line.Size())
			{
				continue;
			}
			const byte uBand = Line.Data()[0];
			pData = Line.Data() + 1;
			uBytes = (uint)Line.Size() - 1;
			if(uBand == BAND_ERROR)
			{
				return Fail("The server says: %s", (const char *)pData);
			}
			if(uBand != BAND_DATA)
			{
				this->ShowMessage(pData, uBytes);
				continue;
			}
		}
		else{
			Line.SetSize(MAX_PACKET);
			uBytes = Request.Read(Line.Data(), MAX_PACKET);
			pData = Line.Data();
			if(uBytes == HTTP_FAILED)
			{
				return false;
			}
			if(!uBytes)
			{
				break;
			}
		}
		if(Pack.Write(pData, uBytes) != uBytes)
		{
			return FailFile("Could not write", sPackPath);
		}
		uTotal += uBytes;
		Shown.UpdateBytes(uTotal);
	}
	Shown.Finish();

	pShallow->Clear();
	for(uint uIndex = 0; uIndex < Shallow.Count(); uIndex++)
	{
		pShallow->Add(Shallow[uIndex]);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"unpack ok", and for each ref "ok refs/heads/main" or "ng refs/heads/main why".
bool HttpTransport::ReadReport(ByteBuffer *pReport, PodList<REFCHANGE> *pChanges)
{
	const byte *pAt = pReport->Data();
	size_t uLeft = pReport->Size();
	bool bUnpacked = false;
	while(uLeft >= 4)
	{
		const int iLength = HexDigits(pAt);
		if(iLength < 4)
		{
			break;		//The end.
		}
		if((size_t)iLength > uLeft)
		{
			return Fail("The answer of the server is not valid.");
		}
		char *sLine = CopyOf((const char *)pAt + 4, (uint)iLength - 4);
		pAt += iLength;
		uLeft -= (size_t)iLength;
		RTrim(sLine);
		if(strncmp(sLine, "unpack ", 7) == 0)
		{
			bUnpacked = strcmp(sLine + 7, "ok") == 0;
			if(!bUnpacked)
			{
				Fail("The server could not use what was sent: %s", sLine + 7);
				free(sLine);
				return false;
			}
		}
		else if(strncmp(sLine, "ok ", 3) == 0 || strncmp(sLine, "ng ", 3) == 0)
		{
			const int iReason = IndexOf(sLine + 3, ' ');
			if(iReason >= 0)
			{
				sLine[3 + iReason] = '\0';
			}
			for(uint uChange = 0; uChange < pChanges->Count(); uChange++)
			{
				REFCHANGE *pChange = &(*pChanges)[uChange];
				if(strcmp(pChange->sName, sLine + 3) == 0)
				{
					pChange->bOk = (sLine[0] == 'o');
					snprintf(pChange->sReason, sizeof(pChange->sReason), "%s", iReason >= 0 ? sLine + 4 + iReason : "");
				}
			}
		}
		free(sLine);
	}
	return bUnpacked || Fail("The server did not say if it worked.");
}

bool HttpTransport::Push(PodList<REFCHANGE> *pChanges, PackWriter *pPack)
{
	ByteBuffer Body, Report, Line;
	char sOld[ID_TEXT_SIZE], sNew[ID_TEXT_SIZE], sPath[APPLICATION_MAX_PATH];
	const bool bBands = this->HasFeature("side-band-64k");
	if(!this->HasFeature("report-status"))
	{
		return Fail("This server is too old for Git on TediOS.");
	}
	for(uint uChange = 0; uChange < pChanges->Count(); uChange++)
	{
		REFCHANGE *pChange = &(*pChanges)[uChange];
		pChange->bOk = false;
		strcpy(pChange->sReason, "the server did not say why");
		if(IsZeroId(&pChange->New) && !this->HasFeature("delete-refs"))
		{
			return Fail("This server does not allow to delete a branch.");
		}
		//The features come after a 0.
		ByteBuffer Command;
		Command.AddFormat("%s %s %s", FormatId(&pChange->Old, sOld), FormatId(&pChange->New, sNew), pChange->sName);
		if(!uChange)
		{
			Command.AddByte(0);
			Command.AddFormat(" report-status%s%s", bBands ? " side-band-64k" : "", this->HasFeature("agent") ? " agent=" GIT_AGENT : "");
		}
		Body.AddFormat("%04x", (uint)Command.Size() + 4);
		Body.Add(Command.Data(), Command.Size());
	}
	Body.AddText("0000");

	sPath[0] = '\0';
	if(pPack && (!JoinPath(sPath, this->pRepository->Objects.PackDirectory(), "tmp_push.pack") || !MakeDirectoriesFor(sPath)
		|| !pPack->Write(sPath, this->bQuiet)))
	{
		FileSystem::DeleteFile(sPath);
		return false;
	}
	HttpRequest Request;
	Progress Shown;
	URL Full = this->Url;
	bool bOk = (uint)snprintf(Full.sPath, sizeof(Full.sPath), "%s/git-receive-pack", this->Url.sPath) < sizeof(Full.sPath);
	Shown.SetQuiet(this->bQuiet);
	Shown.Start("Sending");
	bOk = bOk && Request.Start(&Full, this->sAuthorization, "application/x-git-receive-pack-request", "application/x-git-receive-pack-result", &Body,
		sPath[0] ? sPath : NULL, &Shown);
	if(sPath[0])
	{
		FileSystem::DeleteFile(sPath);
	}
	if(!bOk)
	{
		return false;
	}
	Shown.Finish();
	if(Request.Status() != 200)
	{
		return Request.FailStatus(&this->Url);
	}
	while(bBands)
	{
		bool bEnd;
		if(!this->ReadPacket(&Request, &Line, &bEnd))
		{
			return false;
		}
		if(bEnd)
		{
			break;
		}
		const byte uBand = Line.Size() ? Line.Data()[0] : 0;
		if(uBand == BAND_ERROR)
		{
			return Fail("The server says: %s", Line.Text() + 1);
		}
		if(uBand == BAND_DATA)
		{
			Report.Add(Line.Data() + 1, Line.Size() - 1);
		}
		else if(uBand == BAND_MESSAGE)
		{
			this->ShowMessage(Line.Data() + 1, (uint)Line.Size() - 1);
		}
	}
	while(!bBands)
	{
		Line.SetSize(MAX_PACKET);
		const uint uBytes = Request.Read(Line.Data(), MAX_PACKET);
		if(uBytes == HTTP_FAILED)
		{
			return false;
		}
		if(!uBytes)
		{
			break;
		}
		Report.Add(Line.Data(), uBytes);
	}
	return this->ReadReport(&Report, pChanges);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
