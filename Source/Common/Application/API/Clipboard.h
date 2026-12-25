////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_CLIPBOARD_H_
#define _API_CLIPBOARD_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The clipboard: one text that all applications share, or the paths of files. It stays when the application that copied it has exited.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Clipboard {
	//Lines end with "\n". At most CLIPBOARD_MAX_SIZE. False if that is too long, or without memory. *pChange gets what Changes() is with this text.
	bool SetText(const char *pText, uint uLength, uint *pChange = NULL);
	char *GetText(uint *pLength);					//With a null at the end. Release it with free(). NULL if it has none, or without memory.
	bool HasText(void);

	//Files and directories, with complete paths. Only the paths are copied: whoever pastes them reads the files. With bMove, it moves them, and calls Clear().
	bool SetFiles(const char *const *sPaths, uint uCount, bool bMove, uint *pChange = NULL);
	char **GetFiles(uint *pCount, bool *pMove);		//Release it with one free(), the paths too. NULL if it has none, or without memory.
	bool HasFiles(void);

	void Clear(void);
	uint Changes(void);								//Another number after each change by any application, never 0.
}

//For the library: paths in one piece, in the format of CLIPBOARD_FILES. Release both with one free().
namespace PackedPaths {
	char *Pack(const char *const *sPaths, uint uCount, bool bMove, uint *pBytes);	//NULL if there are none, or without memory.
	char **Unpack(const char *pData, uint uBytes, uint *pCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
