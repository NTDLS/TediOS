////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCINTILLA_LANGUAGES_CPP_
#define _SCINTILLA_LANGUAGES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Languages.h"
#include "Original/lexilla/include/SciLexer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Keywords. Those of SQL are what SQLite knows. All in lower case for the languages where upper and lower case are the same.

static const char gCppWords[] =
	"alignas alignof and asm auto bool break case catch char char16_t char32_t char8_t class co_await co_return co_yield concept const "
	"const_cast consteval constexpr constinit continue decltype default delete do double dynamic_cast else enum explicit export extern "
	"false final float for friend goto if inline int long mutable namespace new noexcept not nullptr operator or override private "
	"protected public register reinterpret_cast requires restrict return short signed sizeof static static_assert static_cast struct "
	"switch template this thread_local throw true try typedef typeid typename union unsigned using virtual void volatile wchar_t while "
	"xor";

static const char gCsharpWords[] =
	"abstract add alias and as async await base bool break byte case catch char checked class const continue decimal default delegate "
	"do double dynamic else enum event explicit extern false file finally fixed float for foreach from get global goto group if "
	"implicit in init int interface internal into is join let lock long managed nameof namespace new nint not notnull null object on "
	"operator or orderby out override params partial private protected public readonly record ref remove required return sbyte scoped "
	"sealed select set short sizeof stackalloc static string struct switch this throw true try typeof uint ulong unchecked unmanaged "
	"unsafe ushort using value var virtual void volatile when where while with yield";

static const char gJavaWords[] =
	"abstract assert boolean break byte case catch char class const continue default do double else enum extends false final finally "
	"float for goto if implements import instanceof int interface long native new null package private protected public record return "
	"short static strictfp super switch synchronized this throw throws transient true try var void volatile while yield";

static const char gJavascriptWords[] =
	"abstract any as async await boolean break case catch class const constructor continue debugger declare default delete do else enum "
	"export extends false finally for from function get if implements import in instanceof interface keyof let module namespace never "
	"new null number of package private protected public readonly return set static string super switch symbol this throw true try type "
	"typeof undefined unknown var void while with yield";

static const char gSqlWords[] =
	"abort action add after all alter always analyze and as asc attach autoincrement before begin between by cascade case cast check "
	"collate column commit conflict constraint create cross current current_date current_time current_timestamp database default "
	"deferrable deferred delete desc detach distinct do drop each else end escape except exclude exclusive exists explain fail filter "
	"first following for foreign from full generated glob group groups having if ignore immediate in index indexed initially inner "
	"insert instead intersect into is isnull join key last left like limit match materialized natural no not nothing notnull null nulls "
	"of offset on or order others outer over partition plan pragma preceding primary query raise range recursive references regexp "
	"reindex release rename replace restrict returning right rollback row rows savepoint select set table temp temporary then ties to "
	"transaction trigger unbounded union unique update using vacuum values view virtual when where window with without";

static const char gPythonWords[] =
	"False None True and as assert async await break case class continue def del elif else except finally for from global if import in "
	"is lambda match nonlocal not or pass raise return try while with yield";

static const char gLuaWords[] =
	"and break do else elseif end false for function goto if in local nil not or repeat return then true until while";

static const char gBashWords[] =
	"case cd do done echo elif else esac eval exec exit export false fi for function if in local printf read readonly return select set "
	"shift source test then trap true until unset while";

static const char gBatchWords[] =
	"assoc call cd chdir cls color copy date defined del dir do echo else endlocal equ erase errorlevel exist exit for geq goto gtr if "
	"in leq lss md mkdir move neq not nul path pause popd prompt pushd rd rem ren rename rmdir set setlocal shift start time title type "
	"ver verify vol";

static const char gRustWords[] =
	"as async await break const continue crate dyn else enum extern false fn for if impl in let loop match mod move mut pub ref return "
	"self Self static struct super trait true type union unsafe use where while";

static const char gAsmWords[] =
	"adc add and bsf bsr bswap bt btc btr bts call cbw cdq cdqe clc cld cli clts cmc cmova cmovae cmovb cmovbe cmovc cmove cmovg cmovge "
	"cmovl cmovle cmovne cmovnz cmovz cmp cmpsb cmpsd cmpsq cmpsw cmpxchg cmpxchg16b cmpxchg8b cpuid cqo cwd cwde dec div fninit "
	"fxrstor fxsave hlt idiv imul in inc insb insd insw int int3 invd invlpg iret iretd iretq ja jae jb jbe jc je jecxz jg jge jl jle "
	"jmp jna jnae jnb jnbe jnc jne jng jnge jnl jnle jno jnp jns jnz jo jp js jz lahf lea leave lfence lgdt lidt lldt lmsw lock lodsb "
	"lodsd lodsq lodsw loop loope loopne ltr mfence mov movabs movaps movd movdqa movdqu movq movsb movsd movsq movsw movsx movsxd "
	"movups movzx mul neg nop not or out outsb outsd outsw pause pop popa popad popf popfd popfq prefetchnta push pusha pushad pushf "
	"pushfd pushfq rcl rcr rdmsr rdrand rdseed rdtsc rdtscp rep repe repne ret retf retfq retn rol ror sahf sal sar sbb scasb scasd "
	"scasq scasw seta setae setb setbe setc sete setg setge setl setle setne setnz setz sfence sgdt shl shld shr shrd sidt sldt smsw "
	"stc std sti stosb stosd stosq stosw str sub swapgs syscall sysenter sysexit sysret sysretq test ud2 wbinvd wrmsr xadd xchg xlatb "
	"xor xorps xrstor xsave xsetbv";

static const char gAsmRegisters[] =
	"ah al ax bh bl bp bpl bx ch cl cr0 cr2 cr3 cr4 cr8 cs cx dh di dil dl dr0 dr1 dr2 dr3 dr6 dr7 ds dx eax ebp ebx ecx edi edx es esi "
	"esp fs gs r10 r10b r10d r10w r11 r11b r11d r11w r12 r12b r12d r12w r13 r13b r13d r13w r14 r14b r14d r14w r15 r15b r15d r15w r8 r8b "
	"r8d r8w r9 r9b r9d r9w rax rbp rbx rcx rdi rdx rip rsi rsp si sil sp spl ss xmm0 xmm1 xmm2 xmm3 xmm4 xmm5 xmm6 xmm7 xmm8 xmm9 "
	"xmm10 xmm11 xmm12 xmm13 xmm14 xmm15";

static const char gAsmDirectives[] =
	"%assign %define %elif %else %endif %endmacro %endrep %error %if %ifdef %ifidn %ifndef %include %macro %rep %undef absolute align "
	"alignb at bits common cpu db dd default do dq dt dw dy endstruc equ extern global iend incbin istruc org resb resd resq rest resw "
	"section segment struc times use16 use32 use64";

static const char gCssWords[] =
	"align-content align-items align-self animation background background-color background-image background-position background-repeat "
	"background-size border border-bottom border-collapse border-color border-left border-radius border-right border-spacing border- "
	"style border-top border-width bottom box-shadow box-sizing clear clip color content cursor direction display filter flex flex- "
	"basis flex-direction flex-flow flex-grow flex-shrink flex-wrap float font font-family font-size font-style font-weight gap grid "
	"grid-area grid-column grid-row grid-template height justify-content left letter-spacing line-height list-style list-style-type "
	"margin margin-bottom margin-left margin-right margin-top max-height max-width min-height min-width opacity order outline overflow "
	"overflow-x overflow-y padding padding-bottom padding-left padding-right padding-top position right table-layout text-align text- "
	"decoration text-indent text-overflow text-shadow text-transform top transform transition vertical-align visibility white-space "
	"width word-break word-spacing word-wrap z-index";

static const char gHtmlWords[] =
	"a abbr action address alt area article aside async audio b base blockquote body border br button canvas caption cellpadding "
	"cellspacing center charset checked cite class code col colgroup cols colspan content data dd defer del details dfn dialog dir "
	"disabled div dl doctype dt em embed enctype fieldset figcaption figure font footer for form frame frameset h1 h2 h3 h4 h5 h6 head "
	"header height hidden hr href html http-equiv i id iframe img input ins kbd label lang legend li link main map mark max maxlength "
	"media meta method min multiple name nav noscript object ol onclick onload optgroup option output p param placeholder pre progress "
	"q readonly rel required role rows rowspan s samp script section select selected small source span src srcset strike strong style "
	"sub summary sup svg tabindex table target tbody td template textarea tfoot th thead time title tr track tt type u ul value var "
	"video wbr width";

static const char gJsonWords[] =
	"false null true";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const LANGUAGE gLanguages[] = {
	{ "cpp", "cpp", " .c .cc .cpp .cxx .h .hpp .hxx .inl ", { gCppWords, NULL, NULL, NULL } },
	{ "csharp", "cpp", " .cs ", { gCsharpWords, NULL, NULL, NULL } },
	{ "java", "cpp", " .java ", { gJavaWords, NULL, NULL, NULL } },
	{ "javascript", "cpp", " .js .mjs .ts .jsx .tsx ", { gJavascriptWords, NULL, NULL, NULL } },
	{ "json", "json", " .json ", { gJsonWords, NULL, NULL, NULL } },
	{ "sql", "sql", " .sql ", { gSqlWords, NULL, NULL, NULL } },
	{ "markdown", "markdown", " .md .markdown ", { NULL, NULL, NULL, NULL } },
	{ "yaml", "yaml", " .yaml .yml ", { gJsonWords, NULL, NULL, NULL } },
	{ "html", "hypertext", " .htm .html ", { gHtmlWords, gJavascriptWords, NULL, NULL } },
	{ "xml", "xml", " .xml .svg .csproj .props .targets ", { NULL, NULL, NULL, NULL } },
	{ "css", "css", " .css ", { gCssWords, NULL, NULL, NULL } },
	{ "python", "python", " .py ", { gPythonWords, NULL, NULL, NULL } },
	{ "lua", "lua", " .lua ", { gLuaWords, NULL, NULL, NULL } },
	{ "rust", "rust", " .rs ", { gRustWords, NULL, NULL, NULL } },
	{ "bash", "bash", " .sh ", { gBashWords, NULL, NULL, NULL } },
	{ "batch", "batch", " .bat .cmd ", { gBatchWords, NULL, NULL, NULL } },
	{ "asm", "asm", " .asm .inc ", { gAsmWords, NULL, gAsmRegisters, gAsmDirectives } },
	{ "gas", "gas", " .s ", { NULL, NULL, NULL, NULL } },
	{ "makefile", "makefile", " .mak .mk ", { NULL, NULL, NULL, NULL } },
	{ "diff", "diff", " .diff .patch ", { NULL, NULL, NULL, NULL } },
	{ "ini", "props", " .ini .cfg .conf .properties ", { NULL, NULL, NULL, NULL } },
};

//From LexicalStyles.iface of Lexilla, by what the names of the styles say. See README.txt.
static const struct {
	int iLexer;
	const char *sKinds;
} gStyles[] = {
	{ SCLEX_PYTHON, ".cnssksski..cskissssi" },
	{ SCLEX_NIMROD, ".cnssksski..cskissssi" },
	{ SCLEX_CPP, ".cccnkss.i..sssckccksssccscs" },
	{ SCLEX_BULLANT, ".cccnkss.i..sssckccksssccscs" },
	{ SCLEX_TACL, ".cccnkss.i..sssckccksssccscs" },
	{ SCLEX_TAL, ".cccnkss.i..sssckccksssccscs" },
	{ SCLEX_COBOL, ".cccnksski......k" },
	{ SCLEX_D, ".ccccnkkkisss..cccsskkk" },
	{ SCLEX_TCL, ".ccnss......kkkkkkkkcc" },
	{ SCLEX_HTML, ".kkiinss.cik........c.kisse.icc.        ..cccnkkssisss...cccnkkssisss...cnks.s....cnks.s....cnssksski...i..cnssksski...sskniccs" },
	{ SCLEX_XML, ".kkiinss.cik........c.kisse.icc.        ..cccnkkssisss...cccnkkssisss...cnks.s....cnks.s....cnssksski...i..cnssksski...sskniccs" },
	{ SCLEX_PERL, ".eccnkss.i..iiiiis.ssksssssssssc        i..s..........si.s...ss.sss" },
	{ SCLEX_RUBY, ".eccnksski..sii.iksksssssssssk..        .ssss" },
	{ SCLEX_VB, ".cnksi..nskkk..iennccck" },
	{ SCLEX_VBSCRIPT, ".cnksi..nskkk..iennccck" },
	{ SCLEX_POWERBASIC, ".cnksi..nskkk..iennccck" },
	{ SCLEX_BLITZBASIC, ".cnksi..nskkk..iennccck" },
	{ SCLEX_PUREBASIC, ".cnksi..nskkk..iennccck" },
	{ SCLEX_FREEBASIC, ".cnksi..nskkk..iennccck" },
	{ SCLEX_PROPERTIES, ".ckiik" },
	{ SCLEX_LATEX, ".kkickics..ke" },
	{ SCLEX_LUA, ".cccnksssi..skkkkkkki" },
	{ SCLEX_ERRORLIST, "....k" },
	{ SCLEX_BATCH, ".cki.k..i" },
	{ SCLEX_TCMD, ".cki.k....i" },
	{ SCLEX_MAKEFILE, ".ci..k...s" },
	{ SCLEX_DIFF, ".ckk" },
	{ SCLEX_CONF, ".cn..is..k" },
	{ SCLEX_AVE, ".cnk..sns..kkkkkk" },
	{ SCLEX_ADA, ".k.n.ssssice" },
	{ SCLEX_BAAN, ".ccnksi..skkkkkkkk..k..i" },
	{ SCLEX_LISP, ".cnkkis.s...c" },
	{ SCLEX_EIFFEL, ".cnkss..s" },
	{ SCLEX_EIFFELKW, ".cnkss..s" },
	{ SCLEX_NNCRONTAB, ".c.kk..ns" },
	{ SCLEX_FORTH, ".cc..kkkkns" },
	{ SCLEX_MATLAB, ".cknks..s" },
	{ SCLEX_MAXIMA, ".kcnski" },
	{ SCLEX_SCRIPTOL, "..c..cnsssk..ski" },
	{ SCLEX_ASM, ".cns..kk.iicsskcs" },
	{ SCLEX_AS, ".cns..kk.iicsskcs" },
	{ SCLEX_FORTRAN, ".cnsss..kkki.i" },
	{ SCLEX_F77, ".cnsss..kkki.i" },
	{ SCLEX_CSS, ".kkkk....c..kss.i.i.ki.i" },
	{ SCLEX_POV, ".ccn..sskkkkkkkkk" },
	{ SCLEX_LOUT, ".cnkkkks..s" },
	{ SCLEX_ESCRIPT, ".cccnks...kk" },
	{ SCLEX_PS, ".cc.n.ks.i...sse" },
	{ SCLEX_NSIS, ".cssskiiikk.isnk.kc" },
	{ SCLEX_MMIXAL, ".ci......n.ssin.i" },
	{ SCLEX_CLW, ".icsin.skknksi.e" },
	{ SCLEX_LOT, ".k" },
	{ SCLEX_YAML, ".c.kni..e" },
	{ SCLEX_TEX, "...ik" },
	{ SCLEX_METAPOST, "...ik" },
	{ SCLEX_ERLANG, ".cinks..ksi.i.ccccssss" },
	{ SCLEX_OCTAVE, ".cknks..s" },
	{ SCLEX_JULIA, ".cnkkks...siiscsksieki" },
	{ SCLEX_MSSQL, ".ccns..i.ki.ik.i" },
	{ SCLEX_VERILOG, ".cccnkskki..s......ic" },
	{ SCLEX_KIX, ".cssniikk.c" },
	{ SCLEX_GUI4CLI, ".cci.i.ks" },
	{ SCLEX_SPECMAN, ".sccnkskki..ss.....i" },
	{ SCLEX_AU3, ".ccnkkis.i.i" },
	{ SCLEX_APDL, ".ccns.k.kkk.k" },
	{ SCLEX_BASH, ".ecnkss..iisss" },
	{ SCLEX_ASN1, ".c.s.iki.i" },
	{ SCLEX_VHDL, ".ccns..sk.i..ikc" },
	{ SCLEX_CAML, "..kkkkn.ns.scccc" },
	{ SCLEX_HASKELL, "..knssk......cccc.iskc" },
	{ SCLEX_TADS3, "..icc.kn.ssski..siii" },
	{ SCLEX_REBOL, ".cc..sssn.....k...nn.kkkkkkkk" },
	{ SCLEX_SQL, ".cccnkis.....c.ckcciiiii" },
	{ SCLEX_SMALLTALK, ".snci.....i..kis" },
	{ SCLEX_FLAGSHIP, ".cccccckkkknsi..ns.k..cckknsi..s" },
	{ SCLEX_CSOUND, ".cn.s..kkciiiiis" },
	{ SCLEX_INNOSETUP, ".ckiki.ckkss" },
	{ SCLEX_OPAL, ".ccnk.s" },
	{ SCLEX_SPICE, "..kkkn..c" },
	{ SCLEX_CMAKE, ".cssskiii...isn" },
	{ SCLEX_GAP, "..kkkkss.cns" },
	{ SCLEX_PLM, ".csn...k" },
	{ SCLEX_PROGRESS, ".nkssi....cccii" },
	{ SCLEX_ABAQUS, ".ccns.k.kkk.k" },
	{ SCLEX_ASYMPTOTE, ".ccnkss..sck" },
	{ SCLEX_R, ".ckkknss...sssss" },
	{ SCLEX_MAGIK, ".cssn.......kk.ic" },
	{ SCLEX_POWERSHELL, ".cssni..kk.kicssc" },
	{ SCLEX_MYSQL, ".cciiinkkiksss.k.siiik" },
	{ SCLEX_PO, ".c..ss...ci.ssse" },
	{ SCLEX_PASCAL, "..ccciinnksss..s" },
	{ SCLEX_SORCUS, ".kicss..n" },
	{ SCLEX_POWERPRO, ".ccnkkkkss...sssk" },
	{ SCLEX_SML, "..kkkkn.ns.scccc" },
	{ SCLEX_MARKDOWN, "..nnnnkkkkkk.nnc.kisss..k" },
	{ SCLEX_TXT2TAGS, "..ssiikkkkkks..ss.isssc.i" },
	{ SCLEX_A68K, ".cnnns.ssikiis.iccc" },
	{ SCLEX_MODULA, ".c.kkknnnssss..k.s" },
	{ SCLEX_COFFEESCRIPT, ".cccnkss.i..sssckccksscsci" },
	{ SCLEX_AVS, ".cccn..ssk..k.i" },
	{ SCLEX_ECL, ".ccnsk.s.i..sssckcckkkkc" },
	{ SCLEX_OSCRIPT, ".cccinss..ik.iikii" },
	{ SCLEX_VISUALPROLOG, ".kkkcccc.i.n....sse.s.s" },
	{ SCLEX_STTXT, ".cckik.nn..ssss.ni" },
	{ SCLEX_KVIRC, ".ccskkkkin.ss" },
	{ SCLEX_RUST, ".ccccnkkkkkkksss..niesssss" },
	{ SCLEX_DMAP, ".cnsss..kkk" },
	{ SCLEX_DMIS, ".csnkkk..i" },
	{ SCLEX_REGISTRY, ".c.snikksksi" },
	{ SCLEX_BIBTEX, "...ki.c" },
	{ SCLEX_SREC, "..ii......i" },
	{ SCLEX_IHEX, "..ii......i" },
	{ SCLEX_TEHEX, "..ii......i" },
	{ SCLEX_JSON, ".nssiscc.i.kke" },
	{ SCLEX_EDIFACT, "" },
	{ SCLEX_STATA, ".cccn..sikii" },
	{ SCLEX_SAS, ".cccn..sikiikkik" },
	{ SCLEX_NIM, ".ccccnssksss.se" },
	{ SCLEX_CIL, ".cckkksi..s" },
	{ SCLEX_X12, "...k.k" },
	{ SCLEX_DATAFLEX, "....ciinnkssk" },
	{ SCLEX_HOLLYWOOD, ".ccnk...ssi...n" },
	{ SCLEX_RAKU, ".ecccsccsssssss.ni.kk.i.....k" },
	{ SCLEX_FSHARP, ".kkkkk..ccin.nsss.i" },
	{ SCLEX_ASCIIDOC, ".ssiikkkkkk..sis.ccssiii" },
	{ SCLEX_GDSCRIPT, ".cnsskssk...cski" },
	{ SCLEX_TOML, ".c.kn.ke.sssssns" },
	{ SCLEX_TROFF, "..kn.sc.ssssssssssssssssssss" },
	{ SCLEX_DART, ".ccccsssssssss.s.siink.kkkks" },
	{ SCLEX_ZIG, ".cccn.ssss.kkkkkkss" },
	{ SCLEX_NIX, ".ccsss..snk.kkkks" },
	{ SCLEX_SINEX, ".c..nn" },
	{ SCLEX_ESCSEQ, "" },
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const LANGUAGE *Languages::Find(const char *sName)
{
	for(uint uLanguage = 0; sName && uLanguage < sizeof(gLanguages) / sizeof(gLanguages[0]); uLanguage++)
	{
		if(strcmpi(gLanguages[uLanguage].sName, sName) == 0)
		{
			return &gLanguages[uLanguage];
		}
	}
	return NULL;
}

//If the extension, with its length, is one of the list. Upper and lower case are the same.
static bool HasExtension(const char *sList, const char *sExtension, uint uLength)
{
	for(; *sList; sList++)
	{
		if(sList[0] == ' ' && strnicmp(sList + 1, sExtension, uLength) == 0 && sList[1 + uLength] == ' ')
		{
			return true;
		}
	}
	return false;
}

const LANGUAGE *Languages::FindByFile(const char *sFileName)
{
	const char *sExtension = NULL;
	const char *sName = sFileName;
	for(const char *sChar = sFileName; *sChar; sChar++)
	{
		if(*sChar == '\\' || *sChar == '/')
		{
			sName = sChar + 1;
			sExtension = NULL;
		}
		else if(*sChar == '.')
		{
			sExtension = sChar;
		}
	}
	if(!sExtension)
	{
		return (strcmpi(sName, "Makefile") == 0) ? Find("makefile") : NULL;
	}
	for(uint uLanguage = 0; uLanguage < sizeof(gLanguages) / sizeof(gLanguages[0]); uLanguage++)
	{
		if(HasExtension(gLanguages[uLanguage].sExtensions, sExtension, strlen(sExtension)))
		{
			return &gLanguages[uLanguage];
		}
	}
	return NULL;
}

const char *Languages::Styles(int iLexer)
{
	for(uint uStyles = 0; uStyles < sizeof(gStyles) / sizeof(gStyles[0]); uStyles++)
	{
		if(gStyles[uStyles].iLexer == iLexer)
		{
			return gStyles[uStyles].sKinds;
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
