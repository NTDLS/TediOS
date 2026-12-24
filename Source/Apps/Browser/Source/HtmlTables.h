////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_HTMLTABLES_H_
#define _BROWSER_HTMLTABLES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The names of the elements, only for Html.cpp.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Html.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FLAG_VOID			0x01	//Has no end and nothing inside, like <br>.
#define FLAG_BLOCK			0x02	//Ends an open <p>.
#define FLAG_HEAD			0x04	//Can be in <head>.
#define FLAG_RAW			0x08	//Everything until its end tag is one text.

//In the order of HTMLTAG.
static const struct {
	const char *sName;
	uint uFlags;
} gTags[TAG_COUNT] = {
	{ "", 0 }, { "a", 0 }, { "address", FLAG_BLOCK }, { "article", FLAG_BLOCK }, { "aside", FLAG_BLOCK }, { "b", 0 },
	{ "base", FLAG_VOID | FLAG_HEAD }, { "big", 0 }, { "blockquote", FLAG_BLOCK }, { "body", 0 }, { "br", FLAG_VOID }, { "button", 0 },
	{ "caption", 0 }, { "center", FLAG_BLOCK }, { "cite", 0 }, { "code", 0 }, { "col", FLAG_VOID }, { "colgroup", 0 }, { "dd", FLAG_BLOCK },
	{ "del", 0 }, { "details", FLAG_BLOCK }, { "dfn", 0 }, { "dir", FLAG_BLOCK }, { "div", FLAG_BLOCK }, { "dl", FLAG_BLOCK },
	{ "dt", FLAG_BLOCK }, { "em", 0 }, { "embed", FLAG_VOID }, { "fieldset", FLAG_BLOCK }, { "figcaption", FLAG_BLOCK },
	{ "figure", FLAG_BLOCK }, { "font", 0 }, { "footer", FLAG_BLOCK }, { "form", FLAG_BLOCK }, { "frame", FLAG_VOID }, { "frameset", 0 },
	{ "h1", FLAG_BLOCK }, { "h2", FLAG_BLOCK }, { "h3", FLAG_BLOCK }, { "h4", FLAG_BLOCK }, { "h5", FLAG_BLOCK }, { "h6", FLAG_BLOCK },
	{ "head", 0 }, { "header", FLAG_BLOCK }, { "hr", FLAG_VOID | FLAG_BLOCK }, { "html", 0 }, { "i", 0 }, { "iframe", FLAG_RAW },
	{ "img", FLAG_VOID }, { "input", FLAG_VOID }, { "ins", 0 }, { "kbd", 0 }, { "label", 0 }, { "legend", 0 }, { "li", FLAG_BLOCK },
	{ "link", FLAG_VOID | FLAG_HEAD }, { "listing", FLAG_BLOCK }, { "main", FLAG_BLOCK }, { "mark", 0 }, { "menu", FLAG_BLOCK },
	{ "meta", FLAG_VOID | FLAG_HEAD }, { "nav", FLAG_BLOCK }, { "nobr", 0 }, { "noframes", FLAG_RAW }, { "noscript", FLAG_HEAD },
	{ "object", 0 }, { "ol", FLAG_BLOCK }, { "optgroup", 0 }, { "option", 0 }, { "p", FLAG_BLOCK }, { "param", FLAG_VOID },
	{ "pre", FLAG_BLOCK }, { "q", 0 }, { "s", 0 }, { "samp", 0 }, { "script", FLAG_RAW | FLAG_HEAD }, { "section", FLAG_BLOCK },
	{ "select", 0 }, { "small", 0 }, { "source", FLAG_VOID }, { "span", 0 }, { "strike", 0 }, { "strong", 0 },
	{ "style", FLAG_RAW | FLAG_HEAD }, { "sub", 0 }, { "summary", FLAG_BLOCK }, { "sup", 0 }, { "svg", 0 }, { "table", FLAG_BLOCK },
	{ "tbody", 0 }, { "td", 0 }, { "template", FLAG_HEAD }, { "textarea", FLAG_RAW }, { "tfoot", 0 }, { "th", 0 }, { "thead", 0 },
	{ "title", FLAG_RAW | FLAG_HEAD }, { "tr", 0 }, { "tt", 0 }, { "u", 0 }, { "ul", FLAG_BLOCK }, { "var", 0 }, { "video", 0 },
	{ "wbr", FLAG_VOID }, { "xmp", FLAG_BLOCK | FLAG_RAW }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
