////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DATA_DATAPARSER_H_
#define _DATA_DATAPARSER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the three readers share, only for Data.cpp, Json.cpp, Yaml.cpp and Xml.cpp: building the tree, collecting text,
        and the error with its line.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Data.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Text that grows, for values with escapes. Free() it, or Take() it for a node.
struct DataText {
	char *sText;
	uint uLength;
	uint uSize;

	void Init(void) { this->sText = NULL; this->uLength = 0; this->uSize = 0; }
	bool Add(char cChar);
	bool Add(const char *sText, uint uLength);
	bool AddUTF8(uint uCodePoint);	//As 1 to 4 bytes of UTF-8.
	void Trim(void);				//Removes spaces, tabs and line breaks at both ends.
	char *Take(void);				//The text with a null at the end, which the caller frees; empty afterwards.
	void Free(void);
};

struct DataParser {
	const char *pText;		//Where it is now.
	const char *pEnd;
	uint uLine;				//Of pText, from 1.
	uint uError;
	uint uErrorLine;

	void Init(const char *sText, uint uLength);
	bool Fail(uint uCode);	//Keeps the first error, at uLine. Always false.
	bool Fail(uint uCode, uint uLine);

	//A child at the end of pParent, with a copy of the name. NULL if there is no memory, which it has set as the error.
	DataNode *Add(DataNode *pParent, uint uKind, const char *sName, uint uNameLength);
	bool SetText(DataNode *pNode, const char *sText, uint uLength);	//A copy.
	bool SetText(DataNode *pNode, DataText *pText);						//Takes it.

	static void SetKind(DataNode *pNode, uint uKind) { pNode->uKind = uKind; }
	static void Adopt(DataNode *pNode);		//Its only child goes away, and it gets the kind and children of that child.
	static void FreeNode(DataNode *pNode);	//And its children.
};

char *DataCopy(const char *sText, uint uLength);	//With a null at the end, NULL if there is no memory.
uint DataHexDigit(char cChar);					//0 to 15, or 16 when it is not one.

bool ParseJSON(DataParser *pParser, DataNode *pDocument);
bool ParseYAML(DataParser *pParser, DataNode *pDocument);
bool ParseXML(DataParser *pParser, DataNode *pDocument);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
