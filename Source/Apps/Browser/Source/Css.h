////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_CSS_H_
#define _BROWSER_CSS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    How each element looks: from what it is, its old attributes like bgcolor, the style sheets of the page, and its
        style attribute.
    The style sheets can select with element, .class, #id and several of those, inside other elements. These properties
        count: color, background (a color), font-size, font-weight, font (those two of it), text-align, text-decoration,
        text-transform, white-space, display, visibility, margin, padding, border, width, max-width, height and
        list-style. The others do nothing, and neither do rules that need more, like a:hover.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Html.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NO_COLOR		0xFF000000ul
#define CSS_AUTO		(-1)			//A width or height that is not given.
#define CSS_PERCENT(i)	(-(i) - 100)	//A width as a part of the room: 50% is CSS_PERCENT(50).
#define CSS_IS_PERCENT(i)	((i) <= -100)
#define CSS_TO_PERCENT(i)	(-(i) - 100)

#define DISPLAY_NONE		0
#define DISPLAY_INLINE		1
#define DISPLAY_BLOCK		2
#define DISPLAY_LISTITEM	3
#define DISPLAY_TABLE		4
#define DISPLAY_ROWS		5	//<tbody>
#define DISPLAY_ROW			6
#define DISPLAY_CELL		7

#define LIST_BULLET			0
#define LIST_NUMBER			1
#define LIST_LOWER			2	//a, b, c
#define LIST_UPPER			3
#define LIST_NONE			4

#define CASE_AS_IS			0
#define CASE_UPPER			1
#define CASE_LOWER			2

#define SIDE_TOP			0
#define SIDE_RIGHT			1
#define SIDE_BOTTOM			2
#define SIDE_LEFT			3

struct STYLE {
	//These go on to the elements inside it.
	uint uColor;
	int iFontSize;			//In pixels. The font has one size, of 16: see Scale().
	bool bBold;
	bool bPre;				//The white space counts.
	bool bNoWrap;
	byte uAlign;			//TEXTALIGN_*
	byte uList;				//LIST_*
	byte uCase;				//CASE_*
	uint uBehind;			//The color behind the text of an inline element, NO_COLOR for none.
	bool bUnderline;
	bool bStrike;

	//These do not.
	uint uBack;				//NO_COLOR for none.
	byte uDisplay;			//DISPLAY_*
	bool bMarginAuto;		//Centered, when it has a width.
	short iMargin[4];		//SIDE_*
	short iPadding[4];
	byte uBorder[4];		//The width of the line.
	uint uBorderColor;
	int iWidth;				//CSS_AUTO, pixels, or a CSS_PERCENT().
	int iMaxWidth;
	int iHeight;

	int Scale(void) const { return (this->iFontSize >= 44) ? 3 : (this->iFontSize >= 23) ? 2 : 1; }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class StyleSheet {

public:
	StyleSheet(void);
	~StyleSheet(void);

	void Add(const char *sText);	//The rules of one more style sheet, after the others.
	void Clear(void);

	//Sets pStyle of every element. uLink is the color of links. False without memory.
	bool Apply(HtmlDocument *pDocument, uint uLink);

	static uint ParseColor(const char *sText, uint uDefault);	//"#c00", "#cc0000", "rgb(204, 0, 0)" or "red".

private:
	struct PART {			//"div.note#first": one element of a selector.
		char *sTag;			//NULL for any.
		char *sId;
		char *sClasses;		//"a b": all of them.
		PART *pOutside;		//The element that it has to be in, NULL for none.
	};
	struct RULE {
		PART *pPart;		//The last one, for the element itself.
		uint uWeight;		//A rule with more counts over one with less.
		const char *sDeclarations;
	};

	StyleSheet(const StyleSheet &);
	StyleSheet &operator=(const StyleSheet &);

	char *Copy(const char *pText, uint uLength);
	void *Keep(void *pMemory);			//Freed by Clear().
	void AddRules(const char *pText, const char *pEnd);
	void AddRule(const char *pSelector, const char *pSelectorEnd, const char *sDeclarations);
	PART *ParsePart(const char **ppText, const char *pEnd);
	static bool Matches(const PART *pPart, const HTMLNODE *pNode);
	static bool MatchesOne(const PART *pPart, const HTMLNODE *pNode);
	static void Declare(STYLE *pStyle, const STYLE *pParent, const char *sDeclarations);
	static void Property(STYLE *pStyle, const STYLE *pParent, const char *sName, char *sValue);
	static void ApplyTag(HTMLNODE *pNode, STYLE *pStyle, uint uLink);

	RULE *pRules;			//In the order in which they count.
	uint uRuleCount;
	uint uRuleSize;
	void **pKept;
	uint uKeptCount;
	uint uKeptSize;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
