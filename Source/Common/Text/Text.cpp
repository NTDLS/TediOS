////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DATA_DATA_CPP_
#define _DATA_DATA_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The tree, the paths and loading. The readers are in Json.cpp, Yaml.cpp and Xml.cpp.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API.h"
#include "TextParser.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  Text
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

char *DataCopy(const char *sText, uint uLength)
{
	char *sCopy = (char *)malloc(uLength + 1);
	if(sCopy)
	{
		if(uLength)
		{
			memcpy(sCopy, sText, uLength);
		}
		sCopy[uLength] = '\0';
	}
	return sCopy;
}

uint DataHexDigit(char cChar)
{
	if(cChar >= '0' && cChar <= '9') return cChar - '0';
	if(cChar >= 'a' && cChar <= 'f') return cChar - 'a' + 10;
	if(cChar >= 'A' && cChar <= 'F') return cChar - 'A' + 10;
	return 16;
}

bool DataText::Add(const char *sAdd, uint uAdd)
{
	if(this->uLength + uAdd + 1 > this->uSize)
	{
		uint uNewSize = this->uSize ? this->uSize * 2 : 64;
		while(uNewSize < this->uLength + uAdd + 1)
		{
			uNewSize *= 2;
		}
		char *sNew = (char *)realloc(this->sText, uNewSize);
		if(!sNew)
		{
			return false;
		}
		this->sText = sNew;
		this->uSize = uNewSize;
	}
	memcpy(this->sText + this->uLength, sAdd, uAdd);
	this->uLength += uAdd;
	return true;
}

bool DataText::Add(char cChar)
{
	return this->Add(&cChar, 1);
}

bool DataText::AddUTF8(uint uCode)
{
	char sBytes[4];
	uint uBytes;
	if(uCode < 0x80)
	{
		sBytes[0] = (char)uCode;
		uBytes = 1;
	}
	else if(uCode < 0x800)
	{
		sBytes[0] = (char)(0xC0 | (uCode >> 6));
		sBytes[1] = (char)(0x80 | (uCode & 0x3F));
		uBytes = 2;
	}
	else if(uCode < 0x10000)
	{
		sBytes[0] = (char)(0xE0 | (uCode >> 12));
		sBytes[1] = (char)(0x80 | ((uCode >> 6) & 0x3F));
		sBytes[2] = (char)(0x80 | (uCode & 0x3F));
		uBytes = 3;
	}
	else
	{
		sBytes[0] = (char)(0xF0 | ((uCode >> 18) & 0x07));
		sBytes[1] = (char)(0x80 | ((uCode >> 12) & 0x3F));
		sBytes[2] = (char)(0x80 | ((uCode >> 6) & 0x3F));
		sBytes[3] = (char)(0x80 | (uCode & 0x3F));
		uBytes = 4;
	}
	return this->Add(sBytes, uBytes);
}

static bool IsDataSpace(char cChar)
{
	return cChar == ' ' || cChar == '\t' || cChar == '\r' || cChar == '\n';
}

void DataText::Trim(void)
{
	uint uStart = 0;
	while(uStart < this->uLength && IsDataSpace(this->sText[uStart]))
	{
		uStart++;
	}
	uint uEnd = this->uLength;
	while(uEnd > uStart && IsDataSpace(this->sText[uEnd - 1]))
	{
		uEnd--;
	}
	if(uStart)
	{
		memmove(this->sText, this->sText + uStart, uEnd - uStart);
	}
	this->uLength = uEnd - uStart;
}

char *DataText::Take(void)
{
	if(!this->Add('\0'))
	{
		return NULL;
	}
	char *sResult = this->sText;
	this->Init();
	return sResult;
}

void DataText::Free(void)
{
	free(this->sText);
	this->Init();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  DataParser
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DataParser::Init(const char *sText, uint uLength)
{
	this->pText = sText;
	this->pEnd = sText + uLength;
	this->uLine = 1;
	this->uError = DATA_OK;
	this->uErrorLine = 0;
}

bool DataParser::Fail(uint uCode, uint uAtLine)
{
	if(this->uError == DATA_OK)
	{
		this->uError = uCode;
		this->uErrorLine = (uCode == DATA_ERROR_MEMORY) ? 0 : uAtLine;
	}
	return false;
}

bool DataParser::Fail(uint uCode)
{
	return this->Fail(uCode, this->uLine);
}

DataNode *DataParser::Add(DataNode *pParent, uint uKind, const char *sName, uint uNameLength)
{
	DataNode *pNode = (DataNode *)calloc(1, sizeof(DataNode));
	if(pNode)
	{
		pNode->sName = DataCopy(sName, uNameLength);
	}
	if(!pNode || !pNode->sName)
	{
		free(pNode);
		this->Fail(DATA_ERROR_MEMORY);
		return NULL;
	}
	pNode->uKind = uKind;
	pNode->pParent = pParent;
	if(pParent->pLast)
	{
		pParent->pLast->pNext = pNode;
	}
	else
	{
		pParent->pFirst = pNode;
	}
	pParent->pLast = pNode;
	pParent->uCount++;
	return pNode;
}

bool DataParser::SetText(DataNode *pNode, const char *sText, uint uLength)
{
	free(pNode->sText);
	pNode->sText = DataCopy(sText, uLength);
	return pNode->sText ? true : this->Fail(DATA_ERROR_MEMORY);
}

bool DataParser::SetText(DataNode *pNode, DataText *pText)
{
	free(pNode->sText);
	pNode->sText = pText->Take();
	return pNode->sText ? true : this->Fail(DATA_ERROR_MEMORY);
}

void DataParser::Adopt(DataNode *pNode)
{
	DataNode *pOnly = pNode->pFirst;
	pNode->uKind = pOnly->uKind;
	pNode->pFirst = pOnly->pFirst;
	pNode->pLast = pOnly->pLast;
	pNode->uCount = pOnly->uCount;
	for(DataNode *pChild = pNode->pFirst; pChild; pChild = pChild->pNext)
	{
		pChild->pParent = pNode;
	}
	pOnly->pFirst = NULL;
	FreeNode(pOnly);
}

void DataParser::FreeNode(DataNode *pNode)
{
	while(pNode)
	{
		DataNode *pNext = pNode->pNext;
		FreeNode(pNode->pFirst);
		free(pNode->sName);
		free(pNode->sText);
		free(pNode);
		pNode = pNext;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  DataNode
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const DataNode *DataNode::Item(uint uIndex) const
{
	const DataNode *pNode = this->pFirst;
	while(pNode && uIndex--)
	{
		pNode = pNode->pNext;
	}
	return pNode;
}

const DataNode *DataNode::Child(const char *sName) const
{
	for(const DataNode *pNode = this->pFirst; pNode; pNode = pNode->pNext)
	{
		if(strcmp(pNode->sName, sName) == 0)
		{
			return pNode;
		}
	}
	return NULL;
}

//One step of a path: a name (can be empty) and maybe [n].
struct DataStep {
	char sName[256];	//Longer names are cut, and then not found.
	bool bIndex;
	uint uIndex;
};

//Reads the next step at *ppPath and moves past it. False when the path is wrong, like "a[x]" or "a..b".
static bool NextStep(const char **ppPath, DataStep *pStep)
{
	const char *p = *ppPath;
	uint uLength = 0;
	pStep->bIndex = false;
	pStep->uIndex = 0;

	while(*p && *p != '.' && *p != '[')
	{
		if(*p == '\\' && p[1])
		{
			p++;
		}
		if(uLength < sizeof(pStep->sName) - 1)
		{
			pStep->sName[uLength++] = *p;
		}
		p++;
	}
	pStep->sName[uLength] = '\0';

	if(*p == '[')
	{
		p++;
		if(*p < '0' || *p > '9')
		{
			return false;
		}
		while(*p >= '0' && *p <= '9')
		{
			pStep->uIndex = pStep->uIndex * 10 + (*p++ - '0');
		}
		if(*p++ != ']')
		{
			return false;
		}
		pStep->bIndex = true;
	}
	else if(uLength == 0)
	{
		return false;	//Nothing between two dots.
	}

	if(*p == '.')
	{
		p++;
		if(!*p)
		{
			return false;
		}
	}
	else if(*p && *p != '[')
	{
		return false;
	}
	*ppPath = p;
	return true;
}

//How many children of pNode the step names, and the one it picks (NULL if there is none).
//"name[n]": of one list named "name", its items; otherwise all the children named "name". "[n]": all the children.
static const DataNode *TakeStep(const DataNode *pNode, const DataStep *pStep, uint *pCount)
{
	if(!pStep->sName[0])
	{
		*pCount = pNode->Count();
		return pNode->Item(pStep->uIndex);
	}

	const DataNode *pFirst = NULL;
	const DataNode *pPicked = NULL;
	uint uMatches = 0;
	for(const DataNode *pChild = pNode->First(); pChild; pChild = pChild->Next())
	{
		if(strcmp(pChild->Name(), pStep->sName) == 0)
		{
			if(!pFirst)
			{
				pFirst = pChild;
			}
			if(uMatches == pStep->uIndex)
			{
				pPicked = pChild;
			}
			uMatches++;
		}
	}

	if(uMatches == 1 && pFirst->Kind() == DATA_LIST)
	{
		*pCount = pFirst->Count();
		return pStep->bIndex ? pFirst->Item(pStep->uIndex) : pFirst;
	}
	*pCount = uMatches;
	return pStep->bIndex ? pPicked : pFirst;
}

const DataNode *DataNode::Find(const char *sPath) const
{
	const DataNode *pNode = this;
	DataStep Step;
	uint uCount;
	while(pNode && *sPath)
	{
		if(!NextStep(&sPath, &Step))
		{
			return NULL;
		}
		pNode = TakeStep(pNode, &Step, &uCount);
	}
	return pNode;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  DataDocument
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

DataDocument::DataDocument(void)
{
	this->pRoot = NULL;
	this->uFormat = DATA_FORMAT_AUTO;
	this->uError = DATA_OK;
	this->uErrorLine = 0;
}

DataDocument::~DataDocument(void)
{
	this->Clear();
}

void DataDocument::Clear(void)
{
	DataParser::FreeNode(this->pRoot);
	this->pRoot = NULL;
}

static bool HasExtension(const char *sPath, const char *sExtension)
{
	const uint uPath = strlen(sPath);
	const uint uExtension = strlen(sExtension);
	return uPath > uExtension && strcmpi(sPath + uPath - uExtension, sExtension) == 0;
}

bool DataDocument::Load(const char *sPath, uint uFormat)
{
	this->Clear();
	this->uErrorLine = 0;

	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sPath, &Info) || (Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		this->uError = DATA_ERROR_FILE;
		return false;
	}
	if(Info.uSize > DATA_MAX_SIZE)
	{
		this->uError = DATA_ERROR_SIZE;
		return false;
	}

	char *sData = (char *)malloc(Info.uSize ? Info.uSize : 1);
	if(!sData)
	{
		this->uError = DATA_ERROR_MEMORY;
		return false;
	}
	File Input;
	uint uRead = 0;
	if(Input.Open(sPath, FILE_READ))
	{
		while(uRead < Info.uSize)
		{
			const uint uBytes = Input.Read(sData + uRead, (uint)(Info.uSize - uRead));
			if(uBytes == 0 || uBytes == FILE_ERROR)
			{
				break;
			}
			uRead += uBytes;
		}
	}
	if(uRead != Info.uSize)
	{
		free(sData);
		this->uError = DATA_ERROR_FILE;
		return false;
	}

	if(uFormat == DATA_FORMAT_AUTO)
	{
		if(HasExtension(sPath, ".json")) uFormat = DATA_FORMAT_JSON;
		else if(HasExtension(sPath, ".yaml") || HasExtension(sPath, ".yml")) uFormat = DATA_FORMAT_YAML;
		else if(HasExtension(sPath, ".xml")) uFormat = DATA_FORMAT_XML;
	}
	const bool bParsed = this->Parse(sData, uRead, uFormat);
	free(sData);
	return bParsed;
}

bool DataDocument::Parse(const char *sText, uint uLength, uint uFormat)
{
	this->Clear();
	this->uError = DATA_OK;
	this->uErrorLine = 0;
	if(uLength > DATA_MAX_SIZE)
	{
		this->uError = DATA_ERROR_SIZE;
		return false;
	}

	//The UTF-8 byte order mark that some editors write.
	if(uLength >= 3 && (byte)sText[0] == 0xEF && (byte)sText[1] == 0xBB && (byte)sText[2] == 0xBF)
	{
		sText += 3;
		uLength -= 3;
	}

	if(uFormat == DATA_FORMAT_AUTO)
	{
		uint uAt = 0;
		while(uAt < uLength && IsDataSpace(sText[uAt]))
		{
			uAt++;
		}
		const char cFirst = (uAt < uLength) ? sText[uAt] : '\0';
		uFormat = (cFirst == '<') ? DATA_FORMAT_XML : (cFirst == '{' || cFirst == '[') ? DATA_FORMAT_JSON : DATA_FORMAT_YAML;
	}
	this->uFormat = uFormat;

	DataNode *pDocument = (DataNode *)calloc(1, sizeof(DataNode));
	if(pDocument)
	{
		pDocument->sName = DataCopy("", 0);
	}
	if(!pDocument || !pDocument->sName)
	{
		free(pDocument);
		this->uError = DATA_ERROR_MEMORY;
		return false;
	}
	pDocument->uKind = DATA_OBJECT;

	DataParser Parser;
	Parser.Init(sText, uLength);
	bool bParsed;
	switch(uFormat)
	{
		case DATA_FORMAT_JSON: bParsed = ParseJSON(&Parser, pDocument); break;
		case DATA_FORMAT_YAML: bParsed = ParseYAML(&Parser, pDocument); break;
		case DATA_FORMAT_XML: bParsed = ParseXML(&Parser, pDocument); break;
		default: bParsed = Parser.Fail(DATA_ERROR_UNSUPPORTED, 0); break;
	}
	if(!bParsed || Parser.uError != DATA_OK)
	{
		DataParser::FreeNode(pDocument);
		this->uError = (Parser.uError != DATA_OK) ? Parser.uError : DATA_ERROR_SYNTAX;
		this->uErrorLine = Parser.uErrorLine;
		return false;
	}
	this->pRoot = pDocument;
	return true;
}

const DataNode *DataDocument::Find(const char *sPath) const
{
	return this->pRoot ? this->pRoot->Find(sPath) : NULL;
}

const char *DataDocument::GetText(const char *sPath, const char *sDefault) const
{
	const DataNode *pNode = this->Find(sPath);
	//Only an XML element with children has text as well.
	return (pNode && pNode->Text() && pNode->Kind() != DATA_LIST) ? pNode->Text() : sDefault;
}

int DataDocument::GetInt(const char *sPath, int iDefault) const
{
	const char *p = this->GetText(sPath, NULL);
	if(!p)
	{
		return iDefault;
	}
	const bool bNegative = (*p == '-');
	if(*p == '-' || *p == '+')
	{
		p++;
	}
	uint uBase = 10;
	if(p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))
	{
		uBase = 16;
		p += 2;
	}
	if(DataHexDigit(*p) >= uBase)
	{
		return iDefault;
	}
	uint uValue = 0;
	while(DataHexDigit(*p) < uBase)
	{
		const uint uDigit = DataHexDigit(*p++);
		if(uValue > (0xFFFFFFFFu - uDigit) / uBase)
		{
			return iDefault;	//Too large.
		}
		uValue = uValue * uBase + uDigit;
	}
	if(*p || uValue > (bNegative ? 0x80000000u : 0x7FFFFFFFu))
	{
		return iDefault;
	}
	return bNegative ? (int)(0u - uValue) : (int)uValue;
}

bool DataDocument::GetBool(const char *sPath, bool bDefault) const
{
	const char *sText = this->GetText(sPath, NULL);
	if(!sText)
	{
		return bDefault;
	}
	if(!strcmpi(sText, "true") || !strcmpi(sText, "yes") || !strcmpi(sText, "on") || !strcmp(sText, "1"))
	{
		return true;
	}
	if(!strcmpi(sText, "false") || !strcmpi(sText, "no") || !strcmpi(sText, "off") || !strcmp(sText, "0"))
	{
		return false;
	}
	return bDefault;
}

uint DataDocument::Count(const char *sPath) const
{
	const DataNode *pNode = this->pRoot;
	DataStep Step;
	uint uCount = pNode ? pNode->Count() : 0;
	while(pNode && *sPath)
	{
		if(!NextStep(&sPath, &Step))
		{
			return 0;
		}
		pNode = TakeStep(pNode, &Step, &uCount);
		if(!*sPath && Step.bIndex)
		{
			return pNode ? pNode->Count() : 0;	//"list[2]": the children of that item.
		}
	}
	return pNode ? uCount : 0;
}

const char *DataDocument::ErrorText(uint uError)
{
	switch(uError)
	{
		case DATA_OK: return "No error";
		case DATA_ERROR_FILE: return "The file could not be read";
		case DATA_ERROR_SYNTAX: return "The text is not written right";
		case DATA_ERROR_UNSUPPORTED: return "It uses something that TediOS does not read";
		case DATA_ERROR_DEPTH: return "It is nested too deep";
		case DATA_ERROR_SIZE: return "The file is too large";
		case DATA_ERROR_MEMORY: return "There is not enough memory";
	}
	return "Unknown error";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
