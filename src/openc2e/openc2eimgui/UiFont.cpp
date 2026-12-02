#include "UiFont.h"

#include "PixelText.h"
#include "common/backend/Backend.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <imgui.h>
#include <set>
#include <vector>

namespace Openc2eImgui {

namespace {

std::set<char32_t> s_have; // added
std::set<char32_t> s_want; // to add before the next frame
struct Added {
	int rect;
	PixelText::Glyph g;
	int scale = 1; // each of its pixels drawn as so many square
};
std::vector<Added> s_added; // (each rebuild of the font draws them all again)

bool fontHas(ImFont* f, char32_t c) {
	return c <= 0xFFFF && f->FindGlyphNoFallback((ImWchar)c) != nullptr;
}

void preload() {
	static bool done = false;
	if (done)
		return;
	done = true;
	auto range = [](char32_t a, char32_t b) {
		for (char32_t c = a; c <= b; c++)
			s_want.insert(c);
	};
	range(0x0100, 0x024F); // Latin Extended
	range(0x0370, 0x03FF); // Greek
	range(0x0400, 0x04FF); // Cyrillic
	range(0x05D0, 0x05EA); // Hebrew
	range(0x0E01, 0x0E5B); // Thai
	range(0x1EA0, 0x1EF9); // Vietnamese
	range(0x3040, 0x30FF); // kana
	range(0xFE70, 0xFEFC); // Arabic, joined forms
	range(0xFEF5, 0xFEFC);
}

// text that zooms (the Owner's Kit's family tree; owner, 2026-11-28: the
// default font drawn at a fraction of its size "gets illegible", and a plain
// sans instead "breaks the theme"): pixel fonts at their own sizes, and at
// twice them, each pixel a square of four: Fusion Pixel, the font of the
// world's own text (speech bubbles). The kit's own font is the 13.
struct Rung {
	int px;
	const char* file;
	int scale;
	ImFont* font = nullptr;
};
Rung s_ladder[] = {
	{8, "fusion-8.zpf", 1},
	{10, "fusion-10.zpf", 1},
	{16, "fusion-8.zpf", 2},
	{20, "fusion-10.zpf", 2},
	{24, "fusion-12.zpf", 2},
};

// (once: each rung a font of its own in the atlas, its letters (Latin-1)
// added as pictures)
bool addLadder() {
	static bool done = false;
	if (done)
		return false;
	done = true;
	ImGuiIO& io = ImGui::GetIO();
	bool any = false;
	for (Rung& r : s_ladder) {
		int ascent, descent;
		if (!PixelText::fontLine(r.file, ascent, descent))
			continue;
		ImFontConfig cfg;
		static const ImWchar none[] = {0x20, 0x20, 0};
		cfg.GlyphRanges = none;
		cfg.SizePixels = (float)((ascent + descent) * r.scale);
		cfg.OversampleH = cfg.OversampleV = 1;
		cfg.PixelSnapH = true;
		snprintf(cfg.Name, sizeof(cfg.Name), "pixel %d", r.px);
		r.font = io.Fonts->AddFontDefault(&cfg);
		for (char32_t c = 0x20; c <= 0xFF; c++) {
			if (c > 0x7E && c < 0xA0)
				continue;
			PixelText::Glyph g;
			if (!PixelText::fontGlyph(r.file, c, g))
				continue;
			const int w = std::max(1, g.width) * r.scale, h = std::max(1, g.height) * r.scale;
			int id = io.Fonts->AddCustomRectFontGlyph(r.font, (ImWchar)c, w, h, (float)(g.advance * r.scale),
				ImVec2((float)(g.xoff * r.scale), (float)((ascent + g.top) * r.scale)));
			s_added.push_back({id, g, r.scale});
			any = true;
		}
	}
	return any;
}

} // namespace

ImFont* UiPixelFont(float px) {
	ImGuiIO& io = ImGui::GetIO();
	ImFont* best = io.Fonts->Fonts.empty() ? nullptr : io.Fonts->Fonts[0];
	float bestD = std::fabs(px - 13.0f);
	for (Rung& r : s_ladder)
		if (r.font && std::fabs(px - r.px) < bestD)
			best = r.font, bestD = std::fabs(px - r.px);
	return best;
}

// before each frame: adds what was asked for to the default font (Fonts[0]),
// and the zooming pixel fonts the first time
bool UiFontUpdate() {
	preload();
	if (!ImGui::GetCurrentContext())
		return false;
	ImGuiIO& io = ImGui::GetIO();
	if (io.Fonts->Fonts.empty())
		return false;
	const bool ladder = addLadder();
	if (s_want.empty() && !ladder)
		return false;
	ImFont* font = io.Fonts->Fonts[0];
	size_t before = ladder ? 0 : s_added.size();
	// the line's baseline in the default font (its ascent, in whole pixels)
	float base = std::round(font->Ascent);
	for (char32_t c : s_want) {
		if (s_have.count(c) || c > 0xFFFF)
			continue;
		s_have.insert(c);
		if (fontHas(font, c))
			continue;
		PixelText::Glyph g;
		if (!PixelText::uiGlyph(c, g) || !g.width)
			continue;
		// a mark sits over the letter before it
		float xoff = g.mark ? -(float)(g.width + 6) / 2.0f - 1 : (float)g.xoff;
		int id = io.Fonts->AddCustomRectFontGlyph(font, (ImWchar)c, g.width, g.height, g.mark ? 0.0f : (float)g.advance, ImVec2(xoff, base + g.top));
		s_added.push_back({id, g});
	}
	s_want.clear();
	if (s_added.size() == before)
		return false;
	io.Fonts->Build();
	unsigned char* a8;
	int tw, th;
	io.Fonts->GetTexDataAsAlpha8(&a8, &tw, &th);
	for (auto& p : s_added) {
		const ImFontAtlasCustomRect* r = io.Fonts->GetCustomRectByIndex(p.rect);
		int stride = (p.g.width + 7) / 8, s = p.scale;
		for (int y = 0; y < r->Height; y++)
			for (int x = 0; x < r->Width; x++) {
				const int gx = x / s, gy = y / s;
				const bool on = gx < p.g.width && gy < p.g.height && (p.g.bits[gy * stride + gx / 8] & (0x80 >> (gx % 8)));
				a8[(r->Y + y) * tw + r->X + x] = on ? 255 : 0;
			}
	}
	// (the picture in colour is made again from these)
	if (io.Fonts->TexPixelsRGBA32) {
		IM_FREE(io.Fonts->TexPixelsRGBA32);
		io.Fonts->TexPixelsRGBA32 = nullptr;
	}
	return true;
}


void UiFontNeed(const std::string& utf8) {
	for (char32_t c : PixelText::decode(utf8))
		if (c >= 0x100 && !s_have.count(c))
			s_want.insert(c);
}

std::string UiShown(const std::string& utf8) {
	std::string shown = PixelText::encode(PixelText::visualOrder(PixelText::decode(utf8)));
	UiFontNeed(shown);
	return shown;
}

} // namespace Openc2eImgui
