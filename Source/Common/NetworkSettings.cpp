////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NETWORKSETTINGS_CPP_
#define _NETWORKSETTINGS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See NetworkSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "STDLib.H"
#include "String.H"
#include "IpAddress.h"
#include "NetworkSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEFAULT_MASK	0x00FFFFFFu		//255.255.255.0

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Cuts off the spaces at both ends, and the quotes around the rest.
static char *Clean(char *sText)
{
	while(*sText == ' ' || *sText == '\t')
	{
		sText++;
	}
	char *pEnd = sText + strlen(sText);
	while(pEnd > sText && (pEnd[-1] == ' ' || pEnd[-1] == '\t' || pEnd[-1] == '\r'))
	{
		pEnd--;
	}
	if(pEnd - sText >= 2 && (*sText == '"' || *sText == '\'') && pEnd[-1] == *sText)
	{
		sText++;
		pEnd--;
	}
	*pEnd = '\0';
	return sText;
}

//The number as it is written, 10.0.0.1 is 0x0A000001.
static uint HostOrder(uint uIp)
{
	return (uIp << 24) | ((uIp & 0xFF00) << 8) | ((uIp >> 8) & 0xFF00) | (uIp >> 24);
}

//Adds one DNS server. The error, or NULL.
static const char *AddDns(char *sText, SYSNETINFO *pInfo, uint *pCount)
{
	uint uIp;
	if(!ParseIpAddress(Clean(sText), &uIp) || !uIp)
	{
		return "this is not an address like 192.168.1.1";
	}
	if(*pCount == NET_DNS_SERVERS)
	{
		return "there are too many DNS servers, 3 is the most";
	}
	pInfo->uDns[(*pCount)++] = uIp;
	return NULL;
}

//The servers of "dns: 1.1.1.1" or "dns: [1.1.1.1, 8.8.8.8]". The error, or NULL.
static const char *AddDnsList(char *sText, SYSNETINFO *pInfo, uint *pCount)
{
	const uint uLength = strlen(sText);
	if(*sText == '[')
	{
		if(sText[uLength - 1] != ']')
		{
			return "the ] at the end is missing";
		}
		sText[uLength - 1] = '\0';
		sText = Clean(sText + 1);
		if(!*sText)
		{
			return NULL;
		}
	}
	while(sText)
	{
		char *pNext = sText;
		while(*pNext && *pNext != ',')
		{
			pNext++;
		}
		char *pRest = *pNext ? pNext + 1 : NULL;
		*pNext = '\0';
		const char *sError = AddDns(sText, pInfo, pCount);
		if(sError)
		{
			return sError;
		}
		sText = pRest;
	}
	return NULL;
}

//Checks that the parts of a fixed address fit together. The error, or NULL, and the line that it is about.
static const char *Check(SYSNETINFO *pInfo, uint uAddressLine, uint uMaskLine, uint uGatewayLine, uint *pLine)
{
	const uint uIp = HostOrder(pInfo->uIp);
	const uint uHosts = ~HostOrder(pInfo->uMask); //The bits that differ in one network.
	*pLine = uMaskLine;
	if(!pInfo->uMask || (uHosts & (uHosts + 1)))
	{
		return "this is not a subnet mask like 255.255.255.0";
	}
	*pLine = uAddressLine;
	const uint uFirst = uIp >> 24;
	if(uFirst == 0 || uFirst == 127 || uFirst >= 224 || (uHosts > 1 && ((uIp & uHosts) == 0 || (uIp & uHosts) == uHosts)))
	{
		return "a computer can not have this address";
	}
	*pLine = uGatewayLine;
	if(pInfo->uGateway && ((pInfo->uGateway ^ pInfo->uIp) & pInfo->uMask))
	{
		return "the gateway is not in the network of the address";
	}
	if(pInfo->uGateway == pInfo->uIp)
	{
		return "the gateway can not be this computer";
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ParseNetworkSettings(char *sText, NETWORKSETTINGS *pOut)
{
	memset(pOut, 0, sizeof(NETWORKSETTINGS));
	SYSNETINFO *pInfo = &pOut->Info;
	const char *sError = NULL;
	uint uLine = 0;
	uint uDhcpLine = 0, uAddressLine = 0, uMaskLine = 0, uGatewayLine = 0, uDnsCount = 0;
	bool bDhcp = false;
	bool bDnsList = false; //After "dns:", for lines with "- 1.1.1.1".

	if(sText[0] == '\xEF' && sText[1] == '\xBB' && sText[2] == '\xBF')
	{
		sText += 3; //What some editors write in front.
	}
	while(sText && !sError)
	{
		char *sLine = sText;
		while(*sText && *sText != '\n')
		{
			sText++;
		}
		char *pNext = *sText ? sText + 1 : NULL;
		*sText = '\0';
		sText = pNext;
		uLine++;

		for(char *pComment = sLine; *pComment; pComment++)
		{
			if(*pComment == '#' && (pComment == sLine || pComment[-1] == ' ' || pComment[-1] == '\t'))
			{
				*pComment = '\0';
				break;
			}
		}
		sLine = Clean(sLine);
		if(!*sLine || strcmp(sLine, "---") == 0)
		{
			continue;
		}
		if(*sLine == '-')
		{
			sError = bDnsList ? AddDns(sLine + 1, pInfo, &uDnsCount) : "only dns has a list";
			continue;
		}
		bDnsList = false;

		char *pColon = sLine;
		while(*pColon && *pColon != ':')
		{
			pColon++;
		}
		if(!*pColon)
		{
			sError = "a line is a name, a colon and a value";
			continue;
		}
		*pColon = '\0';
		const char *sName = Clean(sLine);
		char *sValue = Clean(pColon + 1);
		uint *pAddress = NULL;
		if(strcmpi(sName, "dhcp") == 0)
		{
			uDhcpLine = uLine;
			bDhcp = strcmpi(sValue, "true") == 0 || strcmpi(sValue, "yes") == 0 || strcmpi(sValue, "on") == 0;
			if(!bDhcp && strcmpi(sValue, "false") != 0 && strcmpi(sValue, "no") != 0 && strcmpi(sValue, "off") != 0)
			{
				sError = "dhcp is true or false";
			}
		}
		else if(strcmpi(sName, "address") == 0)
		{
			pAddress = &pInfo->uIp;
			uAddressLine = uLine;
		}
		else if(strcmpi(sName, "mask") == 0)
		{
			pAddress = &pInfo->uMask;
			uMaskLine = *sValue ? uLine : 0;
		}
		else if(strcmpi(sName, "gateway") == 0)
		{
			pAddress = &pInfo->uGateway;
			uGatewayLine = uLine;
		}
		else if(strcmpi(sName, "dns") == 0)
		{
			bDnsList = !*sValue;
			sError = *sValue ? AddDnsList(sValue, pInfo, &uDnsCount) : NULL;
		}
		else{
			sError = "this setting does not exist, there are dhcp, address, mask, gateway and dns";
		}
		if(pAddress && *sValue && !ParseIpAddress(sValue, pAddress))
		{
			sError = "this is not an address like 192.168.1.1";
		}
	}

	bDhcp = uDhcpLine ? bDhcp : !pInfo->uIp;
	if(!sError && !bDhcp)
	{
		pInfo->uMask = uMaskLine ? pInfo->uMask : DEFAULT_MASK;
		uLine = uDhcpLine;
		sError = pInfo->uIp ? Check(pInfo, uAddressLine, uMaskLine, uGatewayLine, &uLine) : "without DHCP, an address is needed";
	}
	if(sError)
	{
		memset(pInfo, 0, sizeof(SYSNETINFO));
		pOut->uErrorLine = uLine;
		pOut->sError = sError;
		return false;
	}
	if(bDhcp)
	{
		pInfo->uIp = 0; //The others can stay in the file, for later.
		pInfo->uMask = 0;
		pInfo->uGateway = 0;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
