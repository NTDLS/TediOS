# Serial ports

`API/SerialPort.h`. COM1 and COM2, at 115,200 bits per second, 8 bits, no parity, 1 stop bit.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/sprintf.H"

//Sends back all that comes in on COM2.
extern "C" int ApplicationMain(void)
{
	SerialPort Port;
	if(!Port.Open(1))
	{
		printf("\nThere is no COM2.");
		return 1;
	}
	byte uBuffer[256];
	while(!Keyboard::KillCommand())
	{
		const uint uBytes = Port.Read(uBuffer, sizeof(uBuffer));
		if(uBytes)
		{
			Port.Write(uBuffer, uBytes);
		}
		else
		{
			SerialPort::Wait(1000);
		}
	}
	return 0;
}
```

| Member | What it does |
|---|---|
| `Open(uPort)` | 0 is COM1, 1 is COM2. There are `SERIAL_PORTS` (2). `false` if the PC does not have it |
| `Close()`, `IsOpen()` | The kernel also closes it when the process exits |
| `Port()` | Which one it is |
| `Read(pOut, uBytes)` | What has come in, 0 if nothing. Does not wait |
| `Write(pIn, uBytes)` | Sends it, and waits until it is sent |
| `SerialPort::Wait(uMilliseconds)` | Waits until an open port has received something, or after Ctrl+C |

The [log of the kernel](../Guide/Running.md#the-log) goes to COM1, and stops while an application has it open. Bytes can get lost when an application is
too slow: check what comes in, like [comrecv](../Protocols/Serial-Transfer.md) does.
