# VirtualBox

TediOS uses the normal devices of a PC in VirtualBox, and one that only VirtualBox has: the PCI device `80EE:CAFE`, "VMMDev". It tells where the pointer of Windows is, which VirtualBox
calls mouse integration. So the pointer enters and leaves the window by itself. The [driver](Drivers.md) is `Source\Drivers\VirtualBoxMouse`.
Its sound card, AC'97 or Intel HD Audio, has a driver too, see [Drivers](Drivers.md#sound).

[Running](../Guide/Running.md#virtualbox) says how to start TediOS there.

## The device

A request is a structure in memory. Its physical address is written to the I/O port of the device, and when that is done, the answer is in the structure.

| Request | What it is for |
|---|---|
| 50, guest info | Who we are. Must be the first |
| 42, event filter | Which events interrupt |
| 2, set mouse | Whether we want positions |
| 1, get mouse | Where the mouse is, from 0 to 65535, and whether VirtualBox sends positions |
| 41, acknowledge | Which events there were. Ends the interrupt |

The device interrupts when the mouse has moved, or when someone turned mouse integration on or off in the menu. A byte in its memory says whether the interrupt is from this device, because
others can have the same line. Without an interrupt, the driver asks for the position with each packet of the PS/2 mouse.

The log says whether it works:

```
[Kernel] VirtualBox: mouse integration is on, IRQ 11
```

## The mouse

Only the position comes from the device. The buttons and the wheel still come from the PS/2 mouse. `Mouse::HandlePacket()` asks the device for the position when one arrives, so a click is always
where the pointer is, whichever interrupt comes first.

A game that [captures the mouse](../API/Mouse.md#looking-around) needs movements, which have no end at the edge of a window. So `Mouse::Capture()` tells the device that we do not want positions.
VirtualBox then sends movements, and keeps the pointer of Windows after a click in the window. After the game the positions come back.

A machine with a USB tablet, like the one of `BuildAndRunVirtualBox.bat`, uses this too. While a game has the mouse, the positions come from the tablet, as in a
[generation 2 machine of Hyper-V](HyperV.md#the-mouse).
