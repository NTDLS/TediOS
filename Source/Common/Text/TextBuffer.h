////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEXT_TEXTBUFFER_H_
#define _TEXT_TEXTBUFFER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TextBuffer: text or bytes that grow, always with a null at the end.
    Charset: the font of TediOS has the 256 characters of code page 437. The web and most text files use UTF-8 or Windows-1252,
        so their text is converted before it is drawn, with the closest character for what the font does not have.

    An application that uses it names the directory in its Build.bat: BuildApplication.bat "%~dp0" NAME Text
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CHAR_NBSP	((char)0xFF)	//Blank in the font, but not a place to start a new line.

class TextBuffer {

public:
	TextBuffer(void);
	~TextBuffer(void);

	void Add(char cChar);
	void Add(const char *sText);
	void Add(const char *pText, uint uLength);
	void AddNumber(uint uValue);
	//For HTML: & < > " and everything that is not ASCII become entities. sText is in code page 437.
	void AddHtml(const char *sText);
	void Clear(void);					//Keeps the memory.
	bool Reserve(uint uMore);			//Room for this many more bytes. False if there is no memory.
	void Cut(uint uLength);				//Makes it shorter.
	char *Take(void);					//The text, for the caller to free(). Empty afterwards. NULL if it was empty.

	const char *Text(void) const { return this->pText ? this->pText : ""; }
	char *Data(void) { return this->pText; }
	uint Length(void) const { return this->uLength; }
	void SetLength(uint uLength) { this->uLength = uLength; }	//After writing to Data(), in what was reserved.

private:
	TextBuffer(const TextBuffer &);
	TextBuffer &operator=(const TextBuffer &);

	char *pText;
	uint uLength;
	uint uSize;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Charset {
	//The next character of UTF-8 text, moves *ppText past it. A byte that is not UTF-8 is taken as Windows-1252.
	uint NextUTF8(const char **ppText, const char *pEnd);
	uint FromWindows(byte uByte);					//Windows-1252, which is also what pages mean with Latin-1.
	uint FromFont(byte uByte);						//Code page 437 to Unicode.
	//The character of "&...;" in HTML, and moves *ppText past it. 0 if it is not one: then the "&" is only a "&".
	uint Entity(const char **ppText, const char *pTextEnd);
	void AddForFont(TextBuffer *pOut, uint uCode);	//Unicode to code page 437, can be more than one character: "...".
	void AddUTF8(TextBuffer *pOut, uint uCode);
	void UTF8ToFont(TextBuffer *pOut, const char *sText);
	void FontToUTF8(TextBuffer *pOut, const char *sText);
}

//Only the 52 letters of ASCII, unlike isalpha().
inline bool IsLetter(char cChar) { return (cChar >= 'a' && cChar <= 'z') || (cChar >= 'A' && cChar <= 'Z'); }
inline bool IsLetterOrDigit(char cChar) { return IsLetter(cChar) || (cChar >= '0' && cChar <= '9'); }
inline bool IsSpace(char cChar) { return cChar == ' ' || cChar == '\t' || cChar == '\r' || cChar == '\n' || cChar == '\f'; }

char *CopyString(const char *sText);	//free() it. NULL without memory.
void CopyText(char *sOut, uint uSize, const char *sText);	//Cut off at uSize, with a null.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
