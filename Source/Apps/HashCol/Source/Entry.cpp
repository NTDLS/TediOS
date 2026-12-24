////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HASHCOL_ENTRY_CPP_
#define _HASHCOL_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Searches for a text with the same SHA1 hash as the given text: "HashCol [-t threads] <text>". Asks for the text if
        there is none. Uses one thread for each CPU, unless -t says otherwise.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"

#include "../../../Common/SHA1/SHA1.h"
#include "HashCollider.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	static HashCollider HashCol; //Not on the stack of the application, the threads use it.
	unsigned char sHash[41];
	uint uThreads = GetCpuCount();

	const char *sArguments = GetArguments();
	if(sArguments[0] == '-' && (sArguments[1] == 't' || sArguments[1] == 'T') && sArguments[2] == ' ')
	{
		sArguments += 3;
		uThreads = 0;
		while(*sArguments >= '0' && *sArguments <= '9')
		{
			uThreads = uThreads * 10 + (*sArguments++ - '0');
		}
		while(*sArguments == ' ')
		{
			sArguments++;
		}
	}
	const char *sText = sArguments;
	if(!*sText)
	{
		printf("\nText: ");
		sText = Keyboard::GetLine();
		if(!sText)
		{
			return 1;
		}
	}

	const int iLength = strlen(sText);
	SimpleSHA1((const unsigned char *)sText, iLength, sHash);
	printf("\nHash: [%s], Length: %d\n", sHash, iLength);

	if(!HashCol.Initialize(sHash))
	{
		return 1;
	}
	if(!HashCol.Run(4, uThreads))
	{
		printf(Keyboard::KillCommand() ? "\nCanceled.\n" : "No match!\n");
	}

	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
