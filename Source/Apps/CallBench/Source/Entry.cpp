#pragma GCC optimize ("O2")
#include "../../../Common/Application/API.h"
#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
extern "C" int ApplicationMain(void)
{
	if(GetArguments()[0] == 'x') return 7;
	for(int r = 0; r < 3; r++)
	{
		uint t = GetTickCount(); int n = 0;
		for(uint i = 0; i < 200000000u; i++) n += ToUpper((char)i);
		const uint tc = GetTickCount() - t;
		t = GetTickCount(); int bad = 0;
		for(int i = 0; i < 200; i++) { int e = 0; if(RunApplication("C:\\Apps\\CALLBENCH.BXE", "x", &e) != PROCESS_EXITED || e != 7) bad++; }
		const uint ts = GetTickCount() - t;
		t = GetTickCount();
		for(int i = 0; i < 50; i++) { int e = 0; if(RunApplication("C:\\Apps\\CLIBTEST.BXE", "/EXIT", &e) != PROCESS_EXITED) bad++; }
		printf("BENCH 200M calls %u ms (%d), 200 starts %u ms, 50 newlib starts %u ms, bad %d\n", tc, n, ts, GetTickCount() - t, bad);
	}
	return 0;
}
