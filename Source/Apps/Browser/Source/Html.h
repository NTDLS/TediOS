////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_HTML_H_
#define _BROWSER_HTML_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    HtmlDocument: reads HTML into a tree of elements and texts. Any text makes a tree: what is wrong is repaired like
        other browsers do, at least for the usual mistakes, like a missing </p>, </li> or </td>. Scripts are skipped.
    The text is in the characters of the font (see TextBuffer.h), with one space for any white space, but as it is in
        <pre>. The values of attributes are UTF-8, as addresses need them.
    Everything of a document is in blocks of memory that are freed together.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Text/TextBuffer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The elements that the browser knows. The order is that of the names in Html.cpp.
enum HTMLTAG {
	TAG_NONE, TAG_A, TAG_ADDRESS, TAG_ARTICLE, TAG_ASIDE, TAG_B, TAG_BASE, TAG_BIG, TAG_BLOCKQUOTE, TAG_BODY, TAG_BR, TAG_BUTTON,
	TAG_CAPTION, TAG_CENTER, TAG_CITE, TAG_CODE, TAG_COL, TAG_COLGROUP, TAG_DD, TAG_DEL, TAG_DETAILS, TAG_DFN, TAG_DIR, TAG_DIV, TAG_DL,
	TAG_DT, TAG_EM, TAG_EMBED, TAG_FIELDSET, TAG_FIGCAPTION, TAG_FIGURE, TAG_FONT, TAG_FOOTER, TAG_FORM, TAG_FRAME, TAG_FRAMESET, TAG_H1,
	TAG_H2, TAG_H3, TAG_H4, TAG_H5, TAG_H6, TAG_HEAD, TAG_HEADER, TAG_HR, TAG_HTML, TAG_I, TAG_IFRAME, TAG_IMG, TAG_INPUT, TAG_INS,
	TAG_KBD, TAG_LABEL, TAG_LEGEND, TAG_LI, TAG_LINK, TAG_LISTING, TAG_MAIN, TAG_MARK, TAG_MENU, TAG_META, TAG_NAV, TAG_NOBR, TAG_NOFRAMES,
	TAG_NOSCRIPT, TAG_OBJECT, TAG_OL, TAG_OPTGROUP, TAG_OPTION, TAG_P, TAG_PARAM, TAG_PRE, TAG_Q, TAG_S, TAG_SAMP, TAG_SCRIPT, TAG_SECTION,
	TAG_SELECT, TAG_SMALL, TAG_SOURCE, TAG_SPAN, TAG_STRIKE, TAG_STRONG, TAG_STYLE, TAG_SUB, TAG_SUMMARY, TAG_SUP, TAG_SVG, TAG_TABLE,
	TAG_TBODY, TAG_TD, TAG_TEMPLATE, TAG_TEXTAREA, TAG_TFOOT, TAG_TH, TAG_THEAD, TAG_TITLE, TAG_TR, TAG_TT, TAG_U, TAG_UL, TAG_VAR,
	TAG_VIDEO, TAG_WBR, TAG_XMP, TAG_COUNT,
	TAG_UNKNOWN = TAG_COUNT
};

struct STYLE; //See Css.h.
class Control;

struct HTMLATTRIBUTE {
	const char *sName;		//Without capitals.
	const char *sValue;		//"" if it has none.
	HTMLATTRIBUTE *pNext;
};

struct HTMLNODE {
	uint uTag;				//TAG_*, TAG_NONE is a text.
	const char *sName;		//Of the element, also when it is TAG_UNKNOWN.
	const char *sText;		//Of a text, and what is inside <style>, <title> and <textarea>.
	HTMLATTRIBUTE *pAttributes;
	HTMLNODE *pParent;
	HTMLNODE *pFirst;
	HTMLNODE *pLast;
	HTMLNODE *pNext;

	//For the rest of the browser.
	HTMLNODE *pForm;		//Of a field: the <form> that it belongs to, NULL for none.
	STYLE *pStyle;			//NULL for a text: that of its parent counts.
	Control *pControl;		//Of a field of a form.
	int iImage;				//Which picture of the page, -1 for none.
	uint uMeasured;			//The layout that iMinWidth and iMaxWidth are of.
	int iMinWidth;
	int iMaxWidth;
};

class HtmlDocument {

public:
	HtmlDocument(void);
	~HtmlDocument(void);

	//sCharset is what the server said, "" if nothing: then the page itself can say it, or else it is guessed.
	bool Parse(const char *pHtml, uint uLength, const char *sCharset);

	HTMLNODE *Root(void) { return this->pRoot; }
	HTMLNODE *Body(void) { return this->pBody; }	//The whole document if there is none.
	const char *Title(void) { return this->sTitle; }
	const char *BaseUrl(void) { return this->sBase; }	//Of <base>, "" if there is none.

	//In the order of the page: the next after pNode, inside pTop. NULL at the end.
	static HTMLNODE *Next(HTMLNODE *pNode, HTMLNODE *pTop);
	static HTMLNODE *NextSkip(HTMLNODE *pNode, HTMLNODE *pTop);	//After everything inside pNode.
	static const char *Attribute(const HTMLNODE *pNode, const char *sName);	//NULL if it does not have it.
	static int Number(const HTMLNODE *pNode, const char *sName, int iDefault);	//An attribute that is a number.
	static void AddText(HTMLNODE *pNode, TextBuffer *pOut);			//All text inside it.

	void *Allocate(uint uBytes);	//Zeroed, freed with the document. NULL without memory.

private:
	friend class HtmlParser;

	HtmlDocument(const HtmlDocument &);
	HtmlDocument &operator=(const HtmlDocument &);

	struct BLOCK {
		BLOCK *pNext;
		uint uUsed;
		uint uSize;
	};
	BLOCK *pBlocks;			//The last one first.
	HTMLNODE *pRoot;
	HTMLNODE *pBody;
	const char *sTitle;
	const char *sBase;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
