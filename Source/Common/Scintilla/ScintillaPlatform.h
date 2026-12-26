////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCINTILLA_SCINTILLAPLATFORM_H_
#define _SCINTILLA_SCINTILLAPLATFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SurfaceTediOS: how Scintilla draws, with a Painter of the Forms library. Scintilla has classes with the names of ours, like Font and ListBox: those are
        SI::Font and SI::ListBox here.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <set>
#include <optional>
#include <algorithm>
#include <memory>

#include "ScintillaTypes.h"
#include "ScintillaMessages.h"
#include "ScintillaStructures.h"
#include "ILoader.h"
#include "ILexer.h"
#include "Debugging.h"
#include "Geometry.h"
#include "Platform.h"

#include "Bridge.h"
#include "../Text/TextBuffer.h"

namespace SI = Scintilla::Internal;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What SI::Font::Allocate() found. NULL is the font of the BIOS.
class FontTediOS : public SI::Font {
public:
	explicit FontTediOS(const ::Font *pFont) noexcept : pFont(pFont) { }
	const ::Font *const pFont;
};

class SurfaceTediOS : public SI::Surface {
public:
	SurfaceTediOS(void) noexcept = default;
	//iX and iY are where the area of Scintilla is, for the painter and in the form.
	SurfaceTediOS(Painter *pPainter, const Rect &rArea);
	~SurfaceTediOS(void) noexcept override;

	void Init(SI::WindowID wid) override { }
	void Init(SI::SurfaceID sid, SI::WindowID wid) override { }
	std::unique_ptr<SI::Surface> AllocatePixMap(int width, int height) override;
	void SetMode(SI::SurfaceMode mode) override { this->bUTF8 = mode.codePage == UTF8_CODE_PAGE; }
	void Release(void) noexcept override;
	int SupportsFeature(Scintilla::Supports feature) noexcept override;
	bool Initialised(void) override { return true; }
	int LogPixelsY(void) override { return 96; }
	int PixelDivisions(void) override { return 1; }
	int DeviceHeightFont(int points) override { return points; }	//Our fonts have their size in points.

	void LineDraw(SI::Point start, SI::Point end, SI::Stroke stroke) override;
	void PolyLine(const SI::Point *pts, size_t npts, SI::Stroke stroke) override;
	void Polygon(const SI::Point *pts, size_t npts, SI::FillStroke fillStroke) override;
	void RectangleDraw(SI::PRectangle rc, SI::FillStroke fillStroke) override;
	void RectangleFrame(SI::PRectangle rc, SI::Stroke stroke) override;
	void FillRectangle(SI::PRectangle rc, SI::Fill fill) override;
	void FillRectangleAligned(SI::PRectangle rc, SI::Fill fill) override { this->FillRectangle(rc, fill); }
	void FillRectangle(SI::PRectangle rc, SI::Surface &surfacePattern) override;
	void RoundedRectangle(SI::PRectangle rc, SI::FillStroke fillStroke) override;
	void AlphaRectangle(SI::PRectangle rc, SI::XYPOSITION cornerSize, SI::FillStroke fillStroke) override;
	void GradientRectangle(SI::PRectangle rc, const std::vector<SI::ColourStop> &stops, GradientOptions options) override;
	void DrawRGBAImage(SI::PRectangle rc, int width, int height, const unsigned char *pixelsImage) override;
	void Ellipse(SI::PRectangle rc, SI::FillStroke fillStroke) override;
	void Stadium(SI::PRectangle rc, SI::FillStroke fillStroke, Ends ends) override;
	void Copy(SI::PRectangle rc, SI::Point from, SI::Surface &surfaceSource) override;

	std::unique_ptr<SI::IScreenLineLayout> Layout(const SI::IScreenLine *screenLine) override { return {}; }	//Only for text from right to left.

	void DrawTextNoClip(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore, SI::ColourRGBA back) override;
	void DrawTextClipped(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore, SI::ColourRGBA back) override;
	void DrawTextTransparent(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore) override;
	void MeasureWidths(const SI::Font *font_, std::string_view text, SI::XYPOSITION *positions) override;
	SI::XYPOSITION WidthText(const SI::Font *font_, std::string_view text) override;

	void DrawTextNoClipUTF8(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore, SI::ColourRGBA back) override;
	void DrawTextClippedUTF8(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore, SI::ColourRGBA back) override;
	void DrawTextTransparentUTF8(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore) override;
	void MeasureWidthsUTF8(const SI::Font *font_, std::string_view text, SI::XYPOSITION *positions) override;
	SI::XYPOSITION WidthTextUTF8(const SI::Font *font_, std::string_view text) override;

	SI::XYPOSITION Ascent(const SI::Font *font_) override;
	SI::XYPOSITION Descent(const SI::Font *font_) override { return this->Height(font_) - this->Ascent(font_); }
	SI::XYPOSITION InternalLeading(const SI::Font *font_) override { return 0; }
	SI::XYPOSITION Height(const SI::Font *font_) override;
	SI::XYPOSITION AverageCharWidth(const SI::Font *font_) override;

	void SetClip(SI::PRectangle rc) override;
	void PopClip(void) override;
	void FlushCachedState(void) override { }
	void FlushDrawing(void) override { }

	static constexpr int UTF8_CODE_PAGE = 65001;

private:
	//A rectangle with corners that are a part of an ellipse, or cut off when bAngle. The two sides can have others.
	struct Shape {
		double dLeft, dTop, dRight, dBottom;
		double dLeftX, dRightX, dY;		//The size of the corners.
		bool bLeftAngle, bRightAngle;
		bool Row(double dRow, int *pStart, int *pEnd) const;	//The pixels in it at that height. False if there are none.
		Shape Inside(double dBorder) const;
	};
	void DrawShape(const Shape &Outer, SI::FillStroke fillStroke);
	void Fill(const Rect &rArea, SI::ColourRGBA colour);
	void DrawTextAt(SI::PRectangle rc, const SI::Font *font_, SI::XYPOSITION ybase, std::string_view text, SI::ColourRGBA fore, const SI::ColourRGBA *pBack, bool bClip, bool bUTF8);
	double Measure(const ::Font *pFont, std::string_view text, SI::XYPOSITION *positions, bool bUTF8);

	Painter *pPainter = nullptr;	//NULL when it only measures.
	Rect rArea;						//In the form.
	std::vector<Rect> Clips;		//Those before SetClip(), in the form.
	uint *pPixels = nullptr;		//Of a surface that is not on a form.
	bool bUTF8 = false;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
