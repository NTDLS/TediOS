////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEXT_TEXT_H_
#define _TEXT_TEXT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Data: reads JSON, YAML and XML into one simple tree, to get values out of it by a path. It only reads, and only
        what settings files need, see Documentation/Libraries/Data.md for what each format leaves out.

            DataDocument Settings;
            if(!Settings.Load("C:\\System\\Settings.yaml"))
            {
                printf("%s, line %d\n", Settings.ErrorText(), Settings.ErrorLine());
            }
            const char *sName = Settings.GetText("server.name", "TediOS");
            int iPort = Settings.GetInt("server.ports[1]", 80);
            const DataNode *pUsers = Settings.Find("users");
            for(const DataNode *pUser = pUsers ? pUsers->First() : NULL; pUser; pUser = pUser->Next()) ...

    A path is names with dots between them: "server.name". [n] picks one of several, from 0: "ports[1]" is the second
        item of the list "ports", or the second of the elements named "ports" in XML. "[2]" alone is the third child,
        whatever its name, like the items of a list at the top. "@id" is the attribute id of an XML element. A \ makes
        the next character part of the name: "version\.major". Names are compared with case.

    XML: the document has one child, the root element, so paths start with its name: "config.server.@port". An element
        has its attributes and its elements as children, and its text as Text().

    An application that uses it names the directory in its Build.bat: BuildApplication.bat "%~dp0" NAME Data
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DATA_OK					0
#define DATA_ERROR_FILE			1	//The file could not be opened or read.
#define DATA_ERROR_SYNTAX		2	//Not the format, or something in it is wrong. ErrorLine() says where.
#define DATA_ERROR_UNSUPPORTED	3	//It uses something that the reader does not do, like YAML anchors.
#define DATA_ERROR_DEPTH		4	//Nested deeper than DATA_MAX_DEPTH.
#define DATA_ERROR_SIZE			5	//Larger than DATA_MAX_SIZE.
#define DATA_ERROR_MEMORY		6

#define DATA_FORMAT_AUTO		0	//Load(): by the extension, then like Parse(). Parse(): < is XML, { or [ is JSON, else YAML.
#define DATA_FORMAT_JSON		1
#define DATA_FORMAT_YAML		2
#define DATA_FORMAT_XML			3

#define DATA_VALUE				0	//A text, a number, true, or null (Text() is NULL then).
#define DATA_OBJECT				1	//Named children: a JSON object, a YAML mapping, an XML element with children.
#define DATA_LIST				2	//Children without names: a JSON array, a YAML sequence.

#define DATA_MAX_DEPTH			64
#define DATA_MAX_SIZE			(16 * 1024 * 1024)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class DataNode {
public:
	const char *Name(void) const { return this->sName; }	//"" for the items of a list and for the document.
	const char *Text(void) const { return this->sText; }	//The value as it was written, NULL if there is none.
	uint Kind(void) const { return this->uKind; }			//DATA_VALUE, DATA_OBJECT or DATA_LIST.
	uint Count(void) const { return this->uCount; }			//The children.

	const DataNode *First(void) const { return this->pFirst; }	//The first child, NULL if there is none.
	const DataNode *Next(void) const { return this->pNext; }	//The next child of the same parent.
	const DataNode *Parent(void) const { return this->pParent; }
	const DataNode *Item(uint uIndex) const;				//The child at uIndex, NULL past the end.
	const DataNode *Child(const char *sName) const;			//The first child named sName, NULL if there is none.
	const DataNode *Find(const char *sPath) const;			//From this node, like DataDocument::Find().

private:
	friend struct DataParser;
	friend class DataDocument;

	char *sName;
	char *sText;
	uint uKind;
	uint uCount;
	DataNode *pParent;
	DataNode *pFirst;
	DataNode *pLast;
	DataNode *pNext;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class DataDocument {
public:
	DataDocument(void);
	~DataDocument(void);

	bool Load(const char *sPath, uint uFormat = DATA_FORMAT_AUTO);		//False: ErrorText() says why, and it is empty.
	bool Parse(const char *sText, uint uLength, uint uFormat = DATA_FORMAT_AUTO);
	void Clear(void);

	const DataNode *Root(void) const { return this->pRoot; }	//The document, NULL when it is empty.
	const DataNode *Find(const char *sPath) const;			//NULL if there is nothing there. "" is the document.

	//The value at sPath, or the default when there is none there, or it is null, an object or a list.
	const char *GetText(const char *sPath, const char *sDefault = NULL) const;
	int GetInt(const char *sPath, int iDefault = 0) const;		//Also the default when it is not a whole number.
	bool GetBool(const char *sPath, bool bDefault = false) const;	//true, yes, on, 1 or false, no, off, 0, any case.

	//How many there are of sPath[n]: the items of a list, or the elements of that name in XML. 0 when there are none.
	uint Count(const char *sPath) const;

	uint Format(void) const { return this->uFormat; }		//DATA_FORMAT_*, of the last Load() or Parse().
	uint Error(void) const { return this->uError; }			//DATA_*, of the last Load() or Parse().
	uint ErrorLine(void) const { return this->uErrorLine; }	//From 1, 0 when the error is not on a line.
	const char *ErrorText(void) const { return ErrorText(this->uError); }
	static const char *ErrorText(uint uError);

private:
	//Not copied: two objects would free the same nodes.
	DataDocument(const DataDocument &);
	DataDocument &operator=(const DataDocument &);

	DataNode *pRoot;
	uint uFormat;
	uint uError;
	uint uErrorLine;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
