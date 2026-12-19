////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_HTMLTABLES_H_
#define _BROWSER_HTMLTABLES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The names of the elements and of the characters like &eacute;, only for Html.cpp.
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

static const struct {
	const char *sName;
	ushort uCode;
} gEntities[] = {
	{ "amp", '&' }, { "lt", '<' }, { "gt", '>' }, { "quot", '"' }, { "apos", '\'' }, { "nbsp", 0xA0 }, { "AMP", '&' }, { "LT", '<' },
	{ "GT", '>' }, { "QUOT", '"' }, { "iexcl", 0xA1 }, { "cent", 0xA2 }, { "pound", 0xA3 }, { "curren", 0xA4 }, { "yen", 0xA5 },
	{ "brvbar", 0xA6 }, { "sect", 0xA7 }, { "uml", 0xA8 }, { "copy", 0xA9 }, { "ordf", 0xAA }, { "laquo", 0xAB }, { "not", 0xAC },
	{ "shy", 0xAD }, { "reg", 0xAE }, { "macr", 0xAF }, { "deg", 0xB0 }, { "plusmn", 0xB1 }, { "sup2", 0xB2 }, { "sup3", 0xB3 },
	{ "acute", 0xB4 }, { "micro", 0xB5 }, { "para", 0xB6 }, { "middot", 0xB7 }, { "cedil", 0xB8 }, { "sup1", 0xB9 }, { "ordm", 0xBA },
	{ "raquo", 0xBB }, { "frac14", 0xBC }, { "frac12", 0xBD }, { "frac34", 0xBE }, { "iquest", 0xBF }, { "Agrave", 0xC0 },
	{ "Aacute", 0xC1 }, { "Acirc", 0xC2 }, { "Atilde", 0xC3 }, { "Auml", 0xC4 }, { "Aring", 0xC5 }, { "AElig", 0xC6 }, { "Ccedil", 0xC7 },
	{ "Egrave", 0xC8 }, { "Eacute", 0xC9 }, { "Ecirc", 0xCA }, { "Euml", 0xCB }, { "Igrave", 0xCC }, { "Iacute", 0xCD }, { "Icirc", 0xCE },
	{ "Iuml", 0xCF }, { "ETH", 0xD0 }, { "Ntilde", 0xD1 }, { "Ograve", 0xD2 }, { "Oacute", 0xD3 }, { "Ocirc", 0xD4 }, { "Otilde", 0xD5 },
	{ "Ouml", 0xD6 }, { "times", 0xD7 }, { "Oslash", 0xD8 }, { "Ugrave", 0xD9 }, { "Uacute", 0xDA }, { "Ucirc", 0xDB }, { "Uuml", 0xDC },
	{ "Yacute", 0xDD }, { "szlig", 0xDF }, { "agrave", 0xE0 }, { "aacute", 0xE1 }, { "acirc", 0xE2 }, { "atilde", 0xE3 }, { "auml", 0xE4 },
	{ "aring", 0xE5 }, { "aelig", 0xE6 }, { "ccedil", 0xE7 }, { "egrave", 0xE8 }, { "eacute", 0xE9 }, { "ecirc", 0xEA }, { "euml", 0xEB },
	{ "igrave", 0xEC }, { "iacute", 0xED }, { "icirc", 0xEE }, { "iuml", 0xEF }, { "eth", 0xF0 }, { "ntilde", 0xF1 }, { "ograve", 0xF2 },
	{ "oacute", 0xF3 }, { "ocirc", 0xF4 }, { "otilde", 0xF5 }, { "ouml", 0xF6 }, { "divide", 0xF7 }, { "oslash", 0xF8 }, { "ugrave", 0xF9 },
	{ "uacute", 0xFA }, { "ucirc", 0xFB }, { "uuml", 0xFC }, { "yacute", 0xFD }, { "yuml", 0xFF }, { "OElig", 0x152 }, { "oelig", 0x153 },
	{ "Scaron", 0x160 }, { "scaron", 0x161 }, { "ensp", 0x2002 }, { "emsp", 0x2003 }, { "thinsp", 0x2009 }, { "zwnj", 0x200C },
	{ "zwj", 0x200D }, { "ndash", 0x2013 }, { "mdash", 0x2014 }, { "lsquo", 0x2018 }, { "rsquo", 0x2019 }, { "sbquo", 0x201A },
	{ "ldquo", 0x201C }, { "rdquo", 0x201D }, { "bdquo", 0x201E }, { "dagger", 0x2020 }, { "Dagger", 0x2021 }, { "bull", 0x2022 },
	{ "hellip", 0x2026 }, { "permil", 0x2030 }, { "prime", 0x2032 }, { "lsaquo", 0x2039 }, { "rsaquo", 0x203A }, { "euro", 0x20AC },
	{ "trade", 0x2122 }, { "larr", 0x2190 }, { "uarr", 0x2191 }, { "rarr", 0x2192 }, { "darr", 0x2193 }, { "harr", 0x2194 },
	{ "minus", 0x2212 }, { "infin", 0x221E }, { "asymp", 0x2248 }, { "ne", 0x2260 }, { "equiv", 0x2261 }, { "le", 0x2264 }, { "ge", 0x2265 },
	{ "spades", 0x2660 }, { "clubs", 0x2663 }, { "hearts", 0x2665 }, { "diams", 0x2666 }, { "alpha", 0x3B1 }, { "beta", 0x3B2 },
	{ "gamma", 0x3B3 }, { "delta", 0x3B4 }, { "epsilon", 0x3B5 }, { "lambda", 0x3BB }, { "mu", 0x3BC }, { "pi", 0x3C0 }, { "sigma", 0x3C3 },
	{ "tau", 0x3C4 }, { "phi", 0x3C6 }, { "omega", 0x3C9 }, { "Omega", 0x3A9 }, { "Sigma", 0x3A3 }, { "radic", 0x221A }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
