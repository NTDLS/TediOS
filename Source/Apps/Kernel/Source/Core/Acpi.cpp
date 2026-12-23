////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ACPI_CPP_
#define _ACPI_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads the ACPI tables, turns the system off and looks at the power button, see Acpi.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "Acpi.h"
#include "Efi.h"
#include "MemoryManager.h"
#include "Paging.H"
#include "Ports.h"

#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TABLE_HEADER			36		//Bytes, every table but the RSDP starts with it.

//The table "FACP", as offsets in bytes.
#define FACP_DSDT				40
#define FACP_SMI_COMMAND		48		//The port that the BIOS listens to.
#define FACP_ACPI_ENABLE		52		//What to write there.
#define FACP_PM1A_EVENT			56		//The ports of the PM1 registers. There can be a second set, else it is 0.
#define FACP_PM1B_EVENT			60
#define FACP_PM1A_CONTROL		64
#define FACP_PM1B_CONTROL		68
#define FACP_GPE0				80
#define FACP_GPE1				84
#define FACP_PM1_EVENT_SIZE		88		//In bytes: the first half is the status, the second half what interrupts.
#define FACP_GPE0_SIZE			92
#define FACP_GPE1_SIZE			93
#define FACP_FLAGS				112
#define FACP_RESET				116		//Where to write FACP_RESET_VALUE to restart the system.
#define FACP_RESET_VALUE		128
#define FACP_MIN_SIZE			116
//From ACPI 2.0 on, the same with addresses of 64 bits.
#define FACP_X_DSDT				140
#define FACP_X_PM1A_EVENT		148		//An address of ADDRESS_SIZE bytes, like those that follow.
#define FACP_X_PM1B_EVENT		160
#define FACP_X_PM1A_CONTROL		172
#define FACP_X_PM1B_CONTROL		184
#define FACP_X_SIZE				244

#define ADDRESS_SIZE			12		//First the space that it is in, last the address.
#define ADDRESS_NUMBER			4
#define SPACE_PORTS				1

#define RSDP_REVISION			15		//2 or more: there is an XSDT.
#define RSDP_XSDT				24

#define FLAG_CONTROL_BUTTON		(1u << 4)	//The power button is not a fixed one.
#define FLAG_RESET				(1u << 10)	//FACP_RESET is there.
#define FLAG_NO_REGISTERS		(1u << 20)	//"Hardware-reduced": there are no PM1 registers.

#define PM1_STATUS_BUTTON		(1u << 8)	//Writing a 1 clears it.
#define PM1_CONTROL_ENABLED		(1u << 0)	//ACPI is on.
#define PM1_CONTROL_SLEEP		(1u << 13)	//Goes to the state in the type.
#define PM1_CONTROL_TYPE_SHIFT	10
#define PM1_CONTROL_TYPE_MASK	(7u << PM1_CONTROL_TYPE_SHIFT)

#define ENABLE_TIME				1000	//Milliseconds that the BIOS gets to turn ACPI on.

static const byte *gRsdt;				//Or the XSDT, which has the same list with addresses of 64 bits.
static uint gAddressBytes;

static bool gHaveRegisters;
static uint gSmiCommand;
static byte gAcpiEnable;
static uint gEventPorts[2];				//0 if there is none.
static uint gControlPorts[2];
static uint gEventSize;
static uint gGpePorts[2];
static uint gGpeSizes[2];
static bool gFixedButton;
static bool gCanPowerOff;
static byte gOffTypes[2];				//For each control port.
static uint gResetPort;					//0 if there is none.
static byte gResetValue;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint Read32(const byte *pData)
{
	return *(const uint *)pData;
}

static ui64 Read64(const byte *pData)
{
	return *(const ui64 *)pData;
}

static bool Checksum(const byte *pData, uint uBytes)
{
	byte uSum = 0;
	while(uBytes--)
	{
		uSum += *pData++;
	}
	return uSum == 0;
}

static bool IsSignature(const byte *pData, const char *sSignature)
{
	return strncmp((const char *)pData, sSignature, strlen(sSignature)) == 0;
}

//The Root System Description Pointer, in the first KB of the extended BIOS data area or in the BIOS. UEFI has told the loader where it is.
static const byte *FindRsdp(void)
{
	const BOOTEFI *pEfi = Efi::Info();
	if(pEfi)
	{
		const byte *pRsdp = (const byte *)PhysicalToPointer(pEfi->uAcpi);
		return (pEfi->uAcpi && pEfi->uAcpi < BOOT_MAPPED_MEMORY && IsSignature(pRsdp, "RSD PTR ") && Checksum(pRsdp, 20)) ? pRsdp : NULL;
	}

	const uint uEbda = ((uint)*(const ushort *)PhysicalToPointer(0x40E)) << 4;
	const uint uRanges[2][2] = { { uEbda, uEbda + 1024 }, { 0xE0000, 0x100000 } };
	for(uint uRange = (uEbda >= 0x80000 && uEbda < 0xA0000) ? 0 : 1; uRange < 2; uRange++)
	{
		for(uint uAddress = uRanges[uRange][0]; uAddress < uRanges[uRange][1]; uAddress += 16)
		{
			const byte *pRsdp = (const byte *)PhysicalToPointer(uAddress);
			if(IsSignature(pRsdp, "RSD PTR ") && Checksum(pRsdp, 20))
			{
				return pRsdp;
			}
		}
	}
	return NULL;
}

const byte *Acpi::FindTable(const char *sSignature)
{
	const uint uTables = gRsdt ? (Read32(gRsdt + 4) - TABLE_HEADER) / gAddressBytes : 0;
	for(uint uTable = 0; uTable < uTables; uTable++)
	{
		const byte *pAddress = gRsdt + TABLE_HEADER + uTable * gAddressBytes;
		const ui64 uAddress = (gAddressBytes == 8) ? Read64(pAddress) : Read32(pAddress);
		if(!uAddress || uAddress >= BOOT_MAPPED_MEMORY)
		{
			continue;
		}
		const byte *pTable = (const byte *)PhysicalToPointer(uAddress);
		if(IsSignature(pTable, sSignature) && Checksum(pTable, Read32(pTable + 4)))
		{
			return pTable;
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//One number in a package of AML. Returns the byte after it, or NULL if it is something else.
static const byte *ReadNumber(const byte *pCode, byte *pOut)
{
	switch(*pCode)
	{
		case 0x00:	//The codes for the numbers 0 and 1.
		case 0x01:
			*pOut = *pCode;
			return pCode + 1;
		case 0x0A:	//One byte follows.
			*pOut = pCode[1];
			return pCode + 2;
		case 0x0B:	//Two bytes follow.
			*pOut = pCode[1];
			return pCode + 3;
	}
	return NULL;
}

//Looks for "Name(_S5_, Package(){a, b, ...})", which says what to write in the control registers to turn off.
static bool FindOffTypes(const byte *pTable)
{
	const uint uLength = Read32(pTable + 4);
	for(uint uByte = TABLE_HEADER + 1; uByte + 16 <= uLength; uByte++)
	{
		const byte *pCode = pTable + uByte;
		if(!IsSignature(pCode, "_S5_") || pCode[4] != 0x12 || !(pCode[-1] == 0x08 || pCode[-1] == 0x5C))
		{
			continue;
		}
		pCode += 5;
		pCode += 1 + (*pCode >> 6);	//The size of the package, which says how many bytes it has itself.
		pCode++;					//The number of elements.
		if(!(pCode = ReadNumber(pCode, &gOffTypes[0])))
		{
			return false;
		}
		(void)ReadNumber(pCode, &gOffTypes[1]);
		return true;
	}
	return false;
}

//A port in the table "FACP". Tables of newer systems can have it only in the second place.
static uint ReadPort(const byte *pFacp, uint uField, uint uNewField)
{
	const uint uPort = Read32(pFacp + uField);
	if(uPort || Read32(pFacp + 4) < FACP_X_SIZE || pFacp[uNewField] != SPACE_PORTS)
	{
		return uPort;
	}
	return Read32(pFacp + uNewField + ADDRESS_NUMBER);
}

bool Acpi::Initialize(BootStatusMsg bootStatusMsg)
{
	const byte *pRsdp = FindRsdp();
	if(!pRsdp)
	{
	    bootStatusMsg(BMS_FAIL, "Root System Description Pointer not found.");
		return false;
	}
	//The XSDT is the newer one, and the RSDT can be missing then.
	const ui64 uXsdt = (pRsdp[RSDP_REVISION] >= 2) ? Read64(pRsdp + RSDP_XSDT) : 0;
	const byte *pXsdt = (const byte *)PhysicalToPointer(uXsdt);
	const byte *pRsdt = (const byte *)PhysicalToPointer(Read32(pRsdp + 16));
	if(uXsdt && uXsdt < BOOT_MAPPED_MEMORY && IsSignature(pXsdt, "XSDT") && Checksum(pXsdt, Read32(pXsdt + 4)))
	{
		gRsdt = pXsdt;
		gAddressBytes = 8;
	}
	else if(Read32(pRsdp + 16) && IsSignature(pRsdt, "RSDT") && Checksum(pRsdt, Read32(pRsdt + 4)))
	{
		gRsdt = pRsdt;
		gAddressBytes = 4;
	}
	else{
        bootStatusMsg(BMS_FAIL, "Root System Description Pointer signature is invalid.");
		return false;
	}

	const byte *pFacp = FindTable("FACP");
	if(!pFacp || Read32(pFacp + 4) < FACP_MIN_SIZE)
	{
        bootStatusMsg(BMS_FAIL, "Fixed ACPI Description Table not found.");
	    return false;
	}
	if((Read32(pFacp + FACP_FLAGS) & FLAG_RESET) && Read32(pFacp + 4) > FACP_RESET_VALUE && pFacp[FACP_RESET] == SPACE_PORTS)
	{
		gResetPort = Read32(pFacp + FACP_RESET + ADDRESS_NUMBER);
		gResetValue = pFacp[FACP_RESET_VALUE];
	}
	if(Read32(pFacp + FACP_FLAGS) & FLAG_NO_REGISTERS)
	{
		bootStatusMsg(BMS_VERBOSE, "Hardware-reduced ACPI: no power button and no turning off.");
		return true;
	}
	gSmiCommand = Read32(pFacp + FACP_SMI_COMMAND);
	gAcpiEnable = pFacp[FACP_ACPI_ENABLE];
	gEventPorts[0] = ReadPort(pFacp, FACP_PM1A_EVENT, FACP_X_PM1A_EVENT);
	gEventPorts[1] = ReadPort(pFacp, FACP_PM1B_EVENT, FACP_X_PM1B_EVENT);
	gControlPorts[0] = ReadPort(pFacp, FACP_PM1A_CONTROL, FACP_X_PM1A_CONTROL);
	gControlPorts[1] = ReadPort(pFacp, FACP_PM1B_CONTROL, FACP_X_PM1B_CONTROL);
	gEventSize = pFacp[FACP_PM1_EVENT_SIZE];
	gGpePorts[0] = Read32(pFacp + FACP_GPE0);
	gGpePorts[1] = Read32(pFacp + FACP_GPE1);
	gGpeSizes[0] = pFacp[FACP_GPE0_SIZE];
	gGpeSizes[1] = pFacp[FACP_GPE1_SIZE];
	gFixedButton = !(Read32(pFacp + FACP_FLAGS) & FLAG_CONTROL_BUTTON);
	gHaveRegisters = gEventPorts[0] && gControlPorts[0] && gEventSize >= 4;

	ui64 uDsdt = Read32(pFacp + FACP_DSDT);
	if(!uDsdt && Read32(pFacp + 4) >= FACP_X_SIZE)
	{
		uDsdt = Read64(pFacp + FACP_X_DSDT);
	}
	const byte *pDsdt = (const byte *)PhysicalToPointer(uDsdt);
	gCanPowerOff = gHaveRegisters && uDsdt && uDsdt < BOOT_MAPPED_MEMORY && IsSignature(pDsdt, "DSDT") && FindOffTypes(pDsdt);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Asks the BIOS to leave the power button and the rest to us.
static bool TurnOn(void)
{
	if(!gHaveRegisters)
	{
		return false;
	}
	if(inportw(gControlPorts[0]) & PM1_CONTROL_ENABLED)
	{
		return true;
	}
	if(!gSmiCommand || !gAcpiEnable)
	{
		return false;
	}
	outportb(gSmiCommand, gAcpiEnable);
	const uint uStart = GetTickCount();
	while(!(inportw(gControlPorts[0]) & PM1_CONTROL_ENABLED))
	{
		if(GetTickCount() - uStart > ENABLE_TIME)
		{
			return false;
		}
		Sleep(1);
	}
	return true;
}

bool Acpi::StartPowerButton(void)
{
	const char *sOff = gCanPowerOff ? "can turn off" : "can not turn off";
	if(!gHaveRegisters || !gFixedButton || !TurnOn())
	{
		Serial->Log("ACPI: no power button that we can use, %s", sOff);
		return false;
	}

	//Nothing interrupts: the status is looked at now and then. An interrupt that we do not know the reason of would never stop.
	for(uint uSet = 0; uSet < 2; uSet++)
	{
		if(gEventPorts[uSet])
		{
			outportw(gEventPorts[uSet] + gEventSize / 2, (ushort)0);
		}
		for(uint uByte = gGpeSizes[uSet] / 2; gGpePorts[uSet] && uByte < gGpeSizes[uSet]; uByte++)
		{
			outportb(gGpePorts[uSet] + uByte, (byte)0);
		}
	}
	(void)PowerButtonPressed(); //The press that turned the system on.
	Serial->Log("ACPI: power button, %s", sOff);
	return true;
}

bool Acpi::PowerButtonPressed(void)
{
	bool bPressed = false;
	for(uint uSet = 0; uSet < 2; uSet++)
	{
		if(gEventPorts[uSet] && (inportw(gEventPorts[uSet]) & PM1_STATUS_BUTTON))
		{
			outportw(gEventPorts[uSet], (ushort)PM1_STATUS_BUTTON);
			bPressed = true;
		}
	}
	return bPressed;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Acpi::PowerOff(void)
{
	if(!gCanPowerOff)
	{
		return;
	}
	(void)TurnOn(); //Many systems also turn off without it.
	for(uint uSet = 0; uSet < 2; uSet++)
	{
		if(gControlPorts[uSet])
		{
			const ushort uValue = (inportw(gControlPorts[uSet]) & ~(PM1_CONTROL_TYPE_MASK | PM1_CONTROL_SLEEP))
				| ((gOffTypes[uSet] & 7) << PM1_CONTROL_TYPE_SHIFT);
			outportw(gControlPorts[uSet], uValue);
			outportw(gControlPorts[uSet], (ushort)(uValue | PM1_CONTROL_SLEEP));
		}
	}
	Delay(1000); //It can take a moment.
}

void Acpi::Restart(void)
{
	if(gResetPort)
	{
		outportb(gResetPort, gResetValue);
		Delay(100);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
