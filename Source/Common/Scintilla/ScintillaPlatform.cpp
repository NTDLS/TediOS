////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCINTILLA_SCINTILLAPLATFORM_CPP_
#define _SCINTILLA_SCINTILLAPLATFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What Scintilla needs from the system it runs on, see "Original/scintilla/src/Platform.h": fonts, drawing, the panes that it calls windows, and the list.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ScintillaPlatform.h"

#define LIST_WIDTH_MORE		28	//For the border, the margins and the scroll bar of the list.
#define LIST_TEXT_LEFT		6	//Where the text of the list starts.
#define MIN_LIST_WIDTH		80
#define BOLD_WEIGHT			600	//The fonts of TediOS are normal or bold.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const ::Font *FontOf(const SI::Font *font_)
{
	return font_ ? static_cast<const FontTediOS *>(font_)->pFont : nullptr;
}

static uint ColorOf(SI::ColourRGBA colour)
{
	return (colour.GetRed() << 16) | (colour.GetGreen() << 8) | colour.GetBlue();
}

//The pixels that it covers. A side at half a pixel goes to the right or down, on both sides, so rectangles next to each other touch.
static Rect RectOf(SI::PRectangle rc)
{
	const int iLeft = (int)std::floor(rc.left + 0.5);
	const int iTop = (int)std::floor(rc.top + 0.5);
	return Rect(iLeft, iTop, (int)std::floor(rc.right + 0.5) - iLeft, (int)std::floor(rc.bottom + 0.5) - iTop);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Fonts:

//No name is the font of the BIOS. For one that does not exist, it is the one that the user chose.
std::shared_ptr<SI::Font> SI::Font::Allocate(const FontParameters &fp)
{
	if(!fp.faceName || !*fp.faceName)
	{
		return std::make_shared<FontTediOS>(nullptr);
	}
	const int iSize = std::clamp((int)std::lround(fp.size), FONT_MIN_SIZE, FONT_MAX_SIZE);
	const ::Font *pFont = ::Font::Get(fp.faceName, iSize, (int)fp.weight >= BOLD_WEIGHT);
	return std::make_shared<FontTediOS>(pFont ? pFont : Painter::FixedFont());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Surfaces:

std::unique_ptr<SI::Surface> SI::Surface::Allocate(Scintilla::Technology technology)
{
	return std::make_unique<SurfaceTediOS>();
}

SurfaceTediOS::SurfaceTediOS(Painter *pPainter, const Rect &rArea)
{
	this->pPainter = pPainter;
	this->rArea = rArea;
}

SurfaceTediOS::~SurfaceTediOS(void) noexcept
{
	this->Release();
}

void SurfaceTediOS::Release(void) noexcept
{
	if(this->pPixels)
	{
		delete this->pPainter;
		free(this->pPixels);
	}
	this->pPainter = nullptr;
	this->pPixels = nullptr;
}

std::unique_ptr<SI::Surface> SurfaceTediOS::AllocatePixMap(int width, int height)
{
	auto pSurface = std::make_unique<SurfaceTediOS>();
	width = std::max(width, 1);
	height = std::max(height, 1);
	pSurface->pPixels = (uint *)calloc((size_t)width * height, sizeof(uint));
	if(!pSurface->pPixels)
	{
		throw std::bad_alloc();
	}
	pSurface->pPainter = new Painter(pSurface->pPixels, width, height);
	pSurface->rArea = Rect(0, 0, width, height);
	pSurface->bUTF8 = this->bUTF8;
	return pSurface;
}

int SurfaceTediOS::SupportsFeature(Scintilla::Supports feature) noexcept
{
	return feature == Scintilla::Supports::LineDrawsFinal;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Shapes:

void SurfaceTediOS::Fill(const Rect &rArea, SI::ColourRGBA colour)
{
	if(!this->pPainter || rArea.IsEmpty())
	{
		return;
	}
	if(colour.IsOpaque())
	{
		this->pPainter->FillRect(rArea, ColorOf(colour));
	}
	else{
		this->pPainter->BlendRect(rArea, ColorOf(colour), colour.GetAlpha());
	}
}

void SurfaceTediOS::LineDraw(SI::Point start, SI::Point end, SI::Stroke stroke)
{
	if(this->pPainter)
	{
		this->pPainter->DrawLine((int)std::floor(start.x), (int)std::floor(start.y), (int)std::floor(end.x), (int)std::floor(end.y), ColorOf(stroke.colour));
	}
}

void SurfaceTediOS::PolyLine(const SI::Point *pts, size_t npts, SI::Stroke stroke)
{
	for(size_t uPoint = 1; uPoint < npts; uPoint++)
	{
		this->LineDraw(pts[uPoint - 1], pts[uPoint], stroke);
	}
}

void SurfaceTediOS::Polygon(const SI::Point *pts, size_t npts, SI::FillStroke fillStroke)
{
	if(npts < 2)
	{
		return;
	}
	double dTop = pts[0].y;
	double dBottom = pts[0].y;
	for(size_t uPoint = 1; uPoint < npts; uPoint++)
	{
		dTop = std::min(dTop, (double)pts[uPoint].y);
		dBottom = std::max(dBottom, (double)pts[uPoint].y);
	}
	std::vector<double> Crossings;
	for(int iY = (int)std::floor(dTop); iY <= (int)std::ceil(dBottom); iY++)
	{
		const double dRow = iY + 0.5;
		Crossings.clear();
		for(size_t uPoint = 0; uPoint < npts; uPoint++)
		{
			const SI::Point &From = pts[uPoint];
			const SI::Point &To = pts[(uPoint + 1) % npts];
			if((From.y <= dRow) != (To.y <= dRow))
			{
				Crossings.push_back(From.x + (dRow - From.y) * (To.x - From.x) / (To.y - From.y));
			}
		}
		std::sort(Crossings.begin(), Crossings.end());
		for(size_t uPair = 0; uPair + 1 < Crossings.size(); uPair += 2)
		{
			const int iStart = (int)std::ceil(Crossings[uPair] - 0.5);
			this->Fill(Rect(iStart, iY, (int)std::ceil(Crossings[uPair + 1] - 0.5) - iStart, 1), fillStroke.fill.colour);
		}
	}
	this->PolyLine(pts, npts, fillStroke.stroke);
	this->LineDraw(pts[npts - 1], pts[0], fillStroke.stroke);
}

void SurfaceTediOS::RectangleDraw(SI::PRectangle rc, SI::FillStroke fillStroke)
{
	this->FillRectangle(rc, fillStroke.fill);
	this->RectangleFrame(rc, fillStroke.stroke);
}

void SurfaceTediOS::RectangleFrame(SI::PRectangle rc, SI::Stroke stroke)
{
	const Rect rFrame = RectOf(rc);
	const int iWidth = std::max(1, (int)std::lround(stroke.width));
	const int iSides = rFrame.iHeight - 2 * iWidth;
	this->Fill(Rect(rFrame.iX, rFrame.iY, rFrame.iWidth, iWidth), stroke.colour);
	this->Fill(Rect(rFrame.iX, rFrame.Bottom() - iWidth, rFrame.iWidth, iWidth), stroke.colour);
	this->Fill(Rect(rFrame.iX, rFrame.iY + iWidth, iWidth, iSides), stroke.colour);
	this->Fill(Rect(rFrame.Right() - iWidth, rFrame.iY + iWidth, iWidth, iSides), stroke.colour);
}

void SurfaceTediOS::FillRectangle(SI::PRectangle rc, SI::Fill fill)
{
	this->Fill(RectOf(rc), fill.colour);
}

//With a pattern, which is repeated from the top left of the area.
void SurfaceTediOS::FillRectangle(SI::PRectangle rc, SI::Surface &surfacePattern)
{
	const SurfaceTediOS &Pattern = static_cast<SurfaceTediOS &>(surfacePattern);
	if(!this->pPainter || !Pattern.pPixels)
	{
		return;
	}
	const Rect rFill = RectOf(rc).Intersect(this->pPainter->Clip());
	for(int iY = rFill.iY; iY < rFill.Bottom(); iY++)
	{
		const uint *pRow = Pattern.pPixels + (iY % Pattern.rArea.iHeight) * Pattern.rArea.iWidth;
		for(int iX = rFill.iX; iX < rFill.Right(); iX++)
		{
			this->pPainter->SetPixel(iX, iY, pRow[iX % Pattern.rArea.iWidth]);
		}
	}
}

//How far a corner goes in, from 0 to 1. dInto is how deep the row is in it, from 0 at the edge to 1.
static double CornerInset(double dInto, bool bAngle)
{
	const double dRest = 1.0 - std::clamp(dInto, 0.0, 1.0);
	return bAngle ? dRest : 1.0 - std::sqrt(1.0 - dRest * dRest);
}

bool SurfaceTediOS::Shape::Row(double dRow, int *pStart, int *pEnd) const
{
	if(dRow < this->dTop || dRow > this->dBottom)
	{
		return false;
	}
	const double dInto = (this->dY > 0) ? std::min(dRow - this->dTop, this->dBottom - dRow) / this->dY : 1.0;
	*pStart = (int)std::ceil(this->dLeft + this->dLeftX * CornerInset(dInto, this->bLeftAngle) - 0.5);
	*pEnd = (int)std::ceil(this->dRight - this->dRightX * CornerInset(dInto, this->bRightAngle) - 0.5);
	return *pEnd > *pStart;
}

SurfaceTediOS::Shape SurfaceTediOS::Shape::Inside(double dBorder) const
{
	Shape Inner = *this;
	Inner.dLeft += dBorder;
	Inner.dTop += dBorder;
	Inner.dRight -= dBorder;
	Inner.dBottom -= dBorder;
	Inner.dLeftX = std::max(0.0, this->dLeftX - dBorder);
	Inner.dRightX = std::max(0.0, this->dRightX - dBorder);
	Inner.dY = std::max(0.0, this->dY - dBorder);
	return Inner;
}

//No pixel is drawn twice, because the colors can be transparent.
void SurfaceTediOS::DrawShape(const Shape &Outer, SI::FillStroke fillStroke)
{
	const Shape Inner = Outer.Inside(std::max(1.0, (double)fillStroke.stroke.width));
	for(int iY = (int)std::floor(Outer.dTop); iY <= (int)std::ceil(Outer.dBottom); iY++)
	{
		int iStart, iEnd, iInnerStart, iInnerEnd;
		if(!Outer.Row(iY + 0.5, &iStart, &iEnd))
		{
			continue;
		}
		if(!Inner.Row(iY + 0.5, &iInnerStart, &iInnerEnd))
		{
			this->Fill(Rect(iStart, iY, iEnd - iStart, 1), fillStroke.stroke.colour);
			continue;
		}
		this->Fill(Rect(iStart, iY, iInnerStart - iStart, 1), fillStroke.stroke.colour);
		this->Fill(Rect(iInnerStart, iY, iInnerEnd - iInnerStart, 1), fillStroke.fill.colour);
		this->Fill(Rect(iInnerEnd, iY, iEnd - iInnerEnd, 1), fillStroke.stroke.colour);
	}
}

void SurfaceTediOS::RoundedRectangle(SI::PRectangle rc, SI::FillStroke fillStroke)
{
	this->AlphaRectangle(rc, 3, fillStroke);
}

void SurfaceTediOS::AlphaRectangle(SI::PRectangle rc, SI::XYPOSITION cornerSize, SI::FillStroke fillStroke)
{
	const double dCorner = std::min((double)cornerSize, std::min(rc.Width(), rc.Height()) / 2.0);
	this->DrawShape({ rc.left, rc.top, rc.right, rc.bottom, dCorner, dCorner, dCorner, false, false }, fillStroke);
}

void SurfaceTediOS::Ellipse(SI::PRectangle rc, SI::FillStroke fillStroke)
{
	const double dX = rc.Width() / 2.0;
	this->DrawShape({ rc.left, rc.top, rc.right, rc.bottom, dX, dX, rc.Height() / 2.0, false, false }, fillStroke);
}

//A rectangle with ends that are half a circle, flat or pointed.
void SurfaceTediOS::Stadium(SI::PRectangle rc, SI::FillStroke fillStroke, Ends ends)
{
	const int iLeft = (int)ends & 0x0F;
	const int iRight = (int)ends & 0xF0;
	const double dY = rc.Height() / 2.0;
	const double dX = std::min(dY, rc.Width() / 2.0);
	this->DrawShape({ rc.left, rc.top, rc.right, rc.bottom, (iLeft == (int)Ends::leftFlat) ? 0.0 : dX, (iRight == (int)Ends::rightFlat) ? 0.0 : dX, dY,
		iLeft == (int)Ends::leftAngle, iRight == (int)Ends::rightAngle }, fillStroke);
}

void SurfaceTediOS::GradientRectangle(SI::PRectangle rc, const std::vector<SI::ColourStop> &stops, GradientOptions options)
{
	const Rect rFill = RectOf(rc);
	const bool bDown = options == GradientOptions::topToBottom;
	const int iSteps = bDown ? rFill.iHeight : rFill.iWidth;
	size_t uStop = 1;
	for(int iStep = 0; iStep < iSteps && stops.size() >= 2; iStep++)
	{
		const double dAt = (iStep + 0.5) / iSteps;
		while(uStop + 1 < stops.size() && dAt > stops[uStop].position)
		{
			uStop++;
		}
		const double dRange = stops[uStop].position - stops[uStop - 1].position;
		const double dPart = (dRange > 0) ? std::clamp((dAt - stops[uStop - 1].position) / dRange, 0.0, 1.0) : 1.0;
		const SI::ColourRGBA colour = stops[uStop - 1].colour.MixedWith(stops[uStop].colour, dPart);
		this->Fill(bDown ? Rect(rFill.iX, rFill.iY + iStep, rFill.iWidth, 1) : Rect(rFill.iX + iStep, rFill.iY, 1, rFill.iHeight), colour);
	}
}

//In the middle when there is more room, and smaller when there is less.
void SurfaceTediOS::DrawRGBAImage(SI::PRectangle rc, int width, int height, const unsigned char *pixelsImage)
{
	const Rect rRoom = RectOf(rc);
	const int iWidth = std::min(width, rRoom.iWidth);
	const int iHeight = std::min(height, rRoom.iHeight);
	const int iLeft = rRoom.iX + (rRoom.iWidth - iWidth) / 2;
	const int iTop = rRoom.iY + (rRoom.iHeight - iHeight) / 2;
	for(int iY = 0; this->pPainter && iY < iHeight; iY++)
	{
		for(int iX = 0; iX < iWidth; iX++)
		{
			const unsigned char *pPixel = pixelsImage + 4 * ((size_t)(iY * height / iHeight) * width + iX * width / iWidth);
			this->pPainter->BlendPixel(iLeft + iX, iTop + iY, (pPixel[0] << 16) | (pPixel[1] << 8) | pPixel[2], pPixel[3]);
		}
	}
}

void SurfaceTediOS::Copy(SI::PRectangle rc, SI::Point from, SI::Surface &surfaceSource)
{
	const SurfaceTediOS &Source = static_cast<SurfaceTediOS &>(surfaceSource);
	if(!this->pPainter || !Source.pPixels)
	{
		return;
	}
	const Rect rTarget = RectOf(rc);
	const int iMoveX = (int)from.x - rTarget.iX;
	const int iMoveY = (int)from.y - rTarget.iY;
	const Rect rCopy = rTarget.Intersect(Source.rArea.Offset(-iMoveX, -iMoveY));
	for(int iY = rCopy.iY; iY < rCopy.Bottom() && rCopy.iWidth > 0; iY++)
	{
		this->pPainter->DrawPixels(Rect(rCopy.iX, iY, rCopy.iWidth, 1), Source.pPixels + (iY + iMoveY) * Source.rArea.iWidth + rCopy.iX + iMoveX, rCopy.iWidth, 1);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Text:

//For each character of UTF-8: what the font has for it, which can be more than one character, and how many bytes it had.
template<typename FUNCTION> static void ForEachCharacter(std::string_view text, FUNCTION Function)
{
	TextBuffer Characters;
	const char *pText = text.data();
	const char *const pEnd = pText + text.size();
	while(pText < pEnd)
	{
		const char *const pStart = pText;
		Characters.Clear();
		Charset::AddForFont(&Characters, Charset::NextUTF8(&pText, pEnd));
		Function(Characters.Text(), pText - pStart);
	}
}

double SurfaceTediOS::Measure(const ::Font *pFont, std::string_view text, SI::XYPOSITION *positions, bool bUTF8)
{
	double dWidth = 0;
	if(!bUTF8)
	{
		for(size_t uByte = 0; uByte < text.size(); uByte++)
		{
			dWidth += pFont ? pFont->CharWidth(text[uByte]) : CHAR_WIDTH;
			if(positions)
			{
				positions[uByte] = dWidth;
			}
		}
		return dWidth;
	}
	ForEachCharacter(text, [&](const char *sCharacters, size_t uBytes)
	{
		for(; *sCharacters; sCharacters++)
		{
			dWidth += pFont ? pFont->CharWidth(*sCharacters) : CHAR_WIDTH;
		}
		for(; positions && uBytes; uBytes--)
		{
			*positions++ = dWidth;
		}
	});
	return dWidth;
}

void SurfaceTediOS::DrawTextAt(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore,
	const SI::ColourRGBA *pBack, bool bClip, bool bUTF8)
{
	if(!this->pPainter)
	{
		return;
	}
	if(pBack)
	{
		this->Fill(RectOf(rc), *pBack);
	}
	if(bClip)
	{
		this->SetClip(rc);
	}
	std::string Converted;
	if(bUTF8)
	{
		ForEachCharacter(text, [&](const char *sCharacters, size_t) { Converted += sCharacters; });
		text = Converted;
	}
	const ::Font *pFont = FontOf(font_);
	this->pPainter->DrawText(pFont, (int)std::floor(rc.left + 0.5), (int)std::lround(ybase - this->Ascent(font_)), text.data(), ColorOf(fore), (int)text.size());
	if(bClip)
	{
		this->PopClip();
	}
}

void SurfaceTediOS::DrawTextNoClip(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore, SI::ColourRGBA back)
{
	this->DrawTextAt(rc, font_, ybase, text, fore, &back, false, this->bUTF8);
}

void SurfaceTediOS::DrawTextClipped(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore, SI::ColourRGBA back)
{
	this->DrawTextAt(rc, font_, ybase, text, fore, &back, true, this->bUTF8);
}

void SurfaceTediOS::DrawTextTransparent(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore)
{
	this->DrawTextAt(rc, font_, ybase, text, fore, nullptr, false, this->bUTF8);
}

void SurfaceTediOS::MeasureWidths(const SI::Font *font_, std::string_view text, SI::XYPOSITION *positions)
{
	this->Measure(FontOf(font_), text, positions, this->bUTF8);
}

SI::XYPOSITION SurfaceTediOS::WidthText(const SI::Font *font_, std::string_view text)
{
	return this->Measure(FontOf(font_), text, nullptr, this->bUTF8);
}

void SurfaceTediOS::DrawTextNoClipUTF8(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore, SI::ColourRGBA back)
{
	this->DrawTextAt(rc, font_, ybase, text, fore, &back, false, true);
}

void SurfaceTediOS::DrawTextClippedUTF8(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore, SI::ColourRGBA back)
{
	this->DrawTextAt(rc, font_, ybase, text, fore, &back, true, true);
}

void SurfaceTediOS::DrawTextTransparentUTF8(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore)
{
	this->DrawTextAt(rc, font_, ybase, text, fore, nullptr, false, true);
}

void SurfaceTediOS::MeasureWidthsUTF8(const SI::Font *font_, std::string_view text, SI::XYPOSITION *positions)
{
	this->Measure(FontOf(font_), text, positions, true);
}

SI::XYPOSITION SurfaceTediOS::WidthTextUTF8(const SI::Font *font_, std::string_view text)
{
	return this->Measure(FontOf(font_), text, nullptr, true);
}

//The bottom of an H: fonts of other sizes on the same line stand on the same height then.
SI::XYPOSITION SurfaceTediOS::Ascent(const SI::Font *font_)
{
	const ::Font *pFont = FontOf(font_);
	return pFont ? pFont->Glyph('H')->iTop + pFont->Glyph('H')->iHeight : LINE_HEIGHT * 3 / 4;
}

SI::XYPOSITION SurfaceTediOS::Height(const SI::Font *font_)
{
	const ::Font *pFont = FontOf(font_);
	return pFont ? pFont->Height() : LINE_HEIGHT;
}

SI::XYPOSITION SurfaceTediOS::AverageCharWidth(const SI::Font *font_)
{
	const ::Font *pFont = FontOf(font_);
	return pFont ? pFont->CharWidth('x') : CHAR_WIDTH;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SurfaceTediOS::SetClip(SI::PRectangle rc)
{
	if(this->pPainter)
	{
		const Rect rNow = this->pPainter->Clip().Offset(this->rArea.iX, this->rArea.iY);
		this->Clips.push_back(rNow);
		this->pPainter->SetClip(RectOf(rc).Offset(this->rArea.iX, this->rArea.iY).Intersect(rNow));
	}
}

void SurfaceTediOS::PopClip(void)
{
	if(this->pPainter && !this->Clips.empty())
	{
		this->pPainter->SetClip(this->Clips.back());
		this->Clips.pop_back();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The panes, which are windows for Scintilla:

static PaneHost *HostOf(SI::WindowID wid)
{
	return static_cast<PaneHost *>(wid);
}

SI::Window::~Window(void) noexcept
{
}

//The control stays until the editor is deleted: this can be called by an event of the control itself.
void SI::Window::Destroy(void) noexcept
{
	if(this->wid)
	{
		HostOf(this->wid)->Display(false);
	}
	this->wid = nullptr;
}

SI::PRectangle SI::Window::GetPosition(void) const
{
	const Rect rArea = this->wid ? HostOf(this->wid)->Area() : Rect();
	return PRectangle::FromInts(rArea.iX, rArea.iY, rArea.Right(), rArea.Bottom());
}

void SI::Window::SetPosition(PRectangle rc)
{
	if(this->wid)
	{
		HostOf(this->wid)->SetArea(RectOf(rc));
	}
}

void SI::Window::SetPositionRelative(PRectangle rc, const Window *relativeTo)
{
	const PRectangle rcOther = relativeTo->GetPosition();
	rc.Move(rcOther.left, rcOther.top);
	this->SetPosition(rc);
}

SI::PRectangle SI::Window::GetClientPosition(void) const
{
	const PRectangle rc = this->GetPosition();
	return PRectangle(0, 0, rc.Width(), rc.Height());
}

void SI::Window::Show(bool show)
{
	if(this->wid)
	{
		HostOf(this->wid)->Display(show);
	}
}

void SI::Window::InvalidateAll(void)
{
	if(this->wid)
	{
		HostOf(this->wid)->Refresh(nullptr);
	}
}

void SI::Window::InvalidateRectangle(PRectangle rc)
{
	if(this->wid)
	{
		const Rect rArea = RectOf(rc);
		HostOf(this->wid)->Refresh(&rArea);
	}
}

//TediOS has one picture for the mouse.
void SI::Window::SetCursor(Cursor curs)
{
}

//The panes are on the form, so that is all the room that they have. Only called for the editor. See from there.
SI::PRectangle SI::Window::GetMonitorRect(Point pt)
{
	if(!this->wid)
	{
		return PRectangle();
	}
	EditorHost *pHost = static_cast<EditorHost *>(HostOf(this->wid));
	const Rect rArea = pHost->Area();
	const Rect rForm = pHost->FormArea().Offset(-rArea.iX, -rArea.iY);
	return PRectangle::FromInts(rForm.iX, rForm.iY, rForm.Right(), rForm.Bottom());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The list. The pictures of its items are not displayed.

SI::ListBox::ListBox(void) noexcept = default;
SI::ListBox::~ListBox(void) noexcept = default;

class ListBoxTediOS : public SI::ListBox {
public:
	void SetFont(const SI::Font *font) override { }		//It has the font of all lists.
	void SetAverageCharWidth(int width) override { }
	void SetVisibleRows(int rows) override { this->iRows = rows; }
	int GetVisibleRows(void) const override { return this->iRows; }
	int CaretFromEdge(void) override { return LIST_TEXT_LEFT; }
	void RegisterImage(int type, const char *xpm_data) override { }
	void RegisterRGBAImage(int type, int width, int height, const unsigned char *pixelsImage) override { }
	void ClearRegisteredImages(void) override { }
	void SetDelegate(SI::IListBoxDelegate *lbDelegate) override { }	//EditorEngine::ListChanged() does it.
	void SetOptions(SI::ListOptions options_) override { }

	void Create(SI::Window &parent, int ctrlID, SI::Point location, int lineHeight_, bool unicodeMode_, Scintilla::Technology technology_) override
	{
		ListHost *pList = static_cast<EditorHost *>(HostOf(parent.GetID()))->List();
		if(!pList)
		{
			throw std::bad_alloc();
		}
		this->wid = static_cast<PaneHost *>(pList);
	}

	SI::PRectangle GetDesiredRect(void) override
	{
		int iWidth = MIN_LIST_WIDTH;
		for(int iItem = 0; iItem < this->Length(); iItem++)
		{
			iWidth = std::max(iWidth, Painter::TextWidth(this->Host()->Item(iItem)) + LIST_WIDTH_MORE);
		}
		const int iHeight = this->Host() ? std::clamp(this->Length(), 1, this->iRows) * this->Host()->ItemHeight() + 2 : 0;
		return SI::PRectangle(0, 0, iWidth, iHeight);
	}

	void Clear(void) noexcept override
	{
		if(this->Host())
		{
			this->Host()->ClearItems();
		}
	}

	void Append(char *s, int type) override
	{
		if(this->Host())
		{
			this->Host()->AddItem(s);
		}
	}

	int Length(void) override { return this->Host() ? this->Host()->ItemCount() : 0; }

	void Select(int n) override
	{
		if(this->Host())
		{
			this->Host()->SelectItem(n);
		}
	}

	int GetSelection(void) override { return this->Host() ? this->Host()->SelectedItem() : -1; }

	int Find(const char *prefix) override
	{
		for(int iItem = 0; iItem < this->Length(); iItem++)
		{
			if(std::string_view(this->Host()->Item(iItem)).starts_with(prefix))
			{
				return iItem;
			}
		}
		return -1;
	}

	std::string GetValue(int n) override { return (n >= 0 && n < this->Length()) ? this->Host()->Item(n) : ""; }

	//Each item can have the number of a picture after it: "name?2".
	void SetList(const char *list, char separator, char typesep) override
	{
		this->Clear();
		for(std::string_view Rest = list; !Rest.empty() && this->Host(); )
		{
			const size_t uEnd = std::min(Rest.find(separator), Rest.size());
			const std::string Item(Rest.substr(0, std::min(Rest.find(typesep), uEnd)));
			this->Host()->AddItem(Item.c_str());
			Rest.remove_prefix(std::min(uEnd + 1, Rest.size()));
		}
	}

private:
	ListHost *Host(void) const noexcept { return this->wid ? static_cast<ListHost *>(HostOf(this->wid)) : nullptr; }

	int iRows = 9;
};

std::unique_ptr<SI::ListBox> SI::ListBox::Allocate(void)
{
	return std::make_unique<ListBoxTediOS>();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The menu is the EditMenu of the control, not the one of Scintilla.

SI::Menu::Menu(void) noexcept : mid(nullptr) { }
void SI::Menu::CreatePopUp(void) { }
void SI::Menu::Destroy(void) noexcept { }
void SI::Menu::Show(Point pt, const Window &w) { }

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static SI::ColourRGBA ThemeColor(uint uColor)
{
	uColor = Theme::Color(uColor);
	return SI::ColourRGBA((uColor >> 16) & 0xFF, (uColor >> 8) & 0xFF, uColor & 0xFF);
}

SI::ColourRGBA SI::Platform::Chrome(void) { return ThemeColor(COLOR_FACE); }
SI::ColourRGBA SI::Platform::ChromeHighlight(void) { return ThemeColor(COLOR_CONTENT); }
const char *SI::Platform::DefaultFont(void) { return Painter::FixedFont() ? Painter::FixedFont()->Name() : ""; }
int SI::Platform::DefaultFontSize(void) { return Painter::FixedFont() ? Painter::FixedFont()->Size() : 12; }
unsigned int SI::Platform::DoubleClickTime(void) { return Application::Prefs()->DoubleClickTime(); }

void SI::Platform::DebugDisplay(const char *s) noexcept { }
void SI::Platform::DebugPrintf(const char *format, ...) noexcept { }
bool SI::Platform::ShowAssertionPopUps(bool assertionPopUps_) noexcept { return false; }
void SI::Platform::Assert(const char *c, const char *file, int line) noexcept { abort(); }

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
