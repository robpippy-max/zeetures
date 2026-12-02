// zplc: art/potion_lift.py. The cage lift over the potion room goes on down
// to its floor (owner, 2026-11-28, with a marked screenshot: "I would like
// the elevator ... to extend down to where the magenta line is ... and the
// pulley bottom ... moved down to under where the elevator will rest at the
// bottom, and the pulley lines attached to it to extend down to there, as
// well"; the approved mock-up). One picture, from the background, drawn
// behind everything (potion-lift.cos places it at 340, 1844, plane -40):
// the pulley's weight painted out of the floor of the room above with the
// rock beside it; the lift's two cables on down from there to the potion
// room's floor, each in one colour, its own averaged over the run above and
// a little darker ("average out the rope/cable sprite, and darken it
// slightly"); and the weight again under where the cage stands.

#include "MadeArt.h"

#include <cmath>

namespace MadeArt {

namespace {

const int X0 = 340, X1 = 376, Y0 = 1844, Y1 = 2352; // the picture
const int OLD_TOP = 1844, OLD_BOTTOM = 1872; // the weight's place now (with its rim)
const int ROCK_DX = -40; // the rock painted over it, from beside it
const int NEW_TOP = 2325; // the weight's top under the cage (its foot at 2329)
const int RUN_Y0 = 1790, RUN_Y1 = 1838; // the cables' run above, for their colour
const int CABLES[] = {351, 352, 363, 364};
const float DARKER = 0.82f;

} // namespace

static Register zplc("zplc", [] {
	Rgba bg = backgroundRegion(X0 + ROCK_DX, RUN_Y0, X1, OLD_BOTTOM);
	if (!bg.w)
		return std::vector<Rgba>();
	auto px = [&](int x, int y) { return bg.at(x - (X0 + ROCK_DX), y - RUN_Y0); };
	auto lum = [&](int x, int y) {
		const uint8_t* p = px(x, y);
		return (p[0] + p[1] + p[2]) / 3.0f;
	};
	Rgba im(X1 - X0, Y1 - Y0);
	auto put = [&](int x, int y, float r, float g, float b, float a) {
		if (x < X0 || x >= X1 || y < Y0 || y >= Y1)
			return;
		uint8_t* q = im.at(x - X0, y - Y0);
		const float da = q[3] / 255.0f, oa = a + da * (1 - a);
		if (oa <= 0)
			return;
		q[0] = (uint8_t)std::lround((r * a + q[0] * da * (1 - a)) / oa);
		q[1] = (uint8_t)std::lround((g * a + q[1] * da * (1 - a)) / oa);
		q[2] = (uint8_t)std::lround((b * a + q[2] * da * (1 - a)) / oa);
		q[3] = (uint8_t)std::lround(oa * 255);
	};
	// the weight painted out
	for (int y = OLD_TOP; y < OLD_BOTTOM; y++)
		for (int x = X0; x < X1; x++) {
			const uint8_t* p = px(x + ROCK_DX, y);
			put(x, y, p[0], p[1], p[2], 1);
		}
	// the cables, each in its averaged colour, as strong as it shows above
	for (int x : CABLES) {
		float sum[3] = {0, 0, 0};
		int on = 0;
		for (int y = RUN_Y0; y < RUN_Y1; y++)
			if (lum(x, y) > 50) {
				const uint8_t* p = px(x, y);
				for (int k = 0; k < 3; k++)
					sum[k] += p[k];
				on++;
			}
		if (!on)
			continue;
		const float a = (float)on / (RUN_Y1 - RUN_Y0);
		for (int y = OLD_TOP; y < NEW_TOP + 3; y++)
			put(x, y, sum[0] / on * DARKER, sum[1] / on * DARKER, sum[2] / on * DARKER, a);
	}
	// the weight under the cage: its own pixels (brighter than the rock round it)
	for (int y = OLD_TOP + 2; y < OLD_BOTTOM - 1; y++)
		for (int x = X0 + 1; x < X1 - 3; x++)
			if (lum(x, y) > 22) {
				const uint8_t* p = px(x, y);
				put(x, NEW_TOP + (y - OLD_TOP - 2), p[0], p[1], p[2], 1);
			}
	return std::vector<Rgba>{im};
});

} // namespace MadeArt
