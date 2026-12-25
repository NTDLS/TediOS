////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCP_COPIER_H_
#define _SCP_COPIER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Copies files and directories between this system and a server, in one of both directions, and displays them with their progress.

    A file that is copied to here gets its name when all of it has come: a connection that ends leaves the old one as it was.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "../../../Common/Ssh/SftpClient.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Copier {
public:
	Copier(SftpClient *pFiles, SshClient *pClient, bool bTree, bool bTimes);

	//sFrom can have * and ? in its last part. bDirectory: sTo has to be a directory. False if anything was not copied, which was displayed.
	bool FromServer(const char *sFrom, const char *sTo, bool bDirectory);
	bool ToServer(const char *sFrom, const char *sTo, bool bDirectory);

private:
	struct NAME {
		char *sName;
		SFTPINFO Info;
	};
	struct NAMES {
		NAME *pNames;
		uint uCount;
		uint uSize;
		const char *sPattern;	//NULL for all.
		bool bFull;				//There was not enough memory.
	};

	bool GetTree(const char *sFrom, const SFTPINFO *pInfo, const char *sTo, uint uDepth);
	bool GetOne(const char *sFrom, const SFTPINFO *pInfo, const char *sTo);
	bool PutTree(const char *sFrom, const char *sTo, uint uDepth);
	bool PutOne(const char *sFrom, const char *sTo);
	bool PutOneOf(const char *sFrom, const char *sTo, bool bInside);

	bool ListNames(const char *sPath, const char *sPattern, NAMES *pOut);
	static void FreeNames(NAMES *pNames);
	static bool OnEntry(void *pNames, const char *sName, const SFTPINFO *pInfo);

	bool Failed(const char *sPath, const char *sWhy);	//Always false.
	void StartProgress(const char *sPath, ui64 uSize);
	void ShowProgress(ui64 uDone, bool bLast);
	static bool OnProgress(void *pCopier, ui64 uDone);
	bool Stopped(void) const { return this->pClient->HasEnded() || Keyboard::KillCommand(); }

	SftpClient *pFiles;
	SshClient *pClient;
	bool bTree;
	bool bTimes;
	Preferences Prefs;			//For the time zone.

	char sName[64];				//Of the file that is copied, as it is displayed.
	ui64 uSize;
	uint uStart;
	uint uLast;
	bool bScreen;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
