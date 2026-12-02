// a03a: art/c1expressions.py's unbox(), alone. The Brown Mouse male's head
// pictures (norn slot a, the youth's, which the adult uses too) have two
// frames, the angry face toward the camera with its eyes open and shut (68
// and 78), drawn on an opaque near-black box ((8, 4, 8), not the format's
// transparent 0), so an angry Brown Mouse facing you showed a dark
// rectangle round his head (owner, 2026-11-29: "fix this box for the actual
// sprites in-game"). Made from the player's own copy whenever the game asks
// for the picture, in its place; every other frame is the game's, pixel for
// pixel. (The rest of the C1 expressions work stays where it is.)

#include "MadeArt.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace MadeArt {

namespace {

// A frame drawn on an opaque dark box (it may have a transparent rim): the
// box, flood-filled from the edges through the rim and colours close to the
// box's, becomes transparent; a frame whose outermost opaque pixels are not
// mostly dark is left alone.
void unbox(Rgba& a) {
	const int w = a.w, h = a.h;
	auto dark = [&](int x, int y) {
		const uint8_t* p = a.at(x, y);
		return p[3] > 0 && std::max({p[0], p[1], p[2]}) < 60;
	};
	std::vector<uint8_t> band(size_t(w) * h, 0);
	for (int y = 0; y < h; y++) {
		int first = -1, last = -1;
		for (int x = 0; x < w; x++)
			if (a.at(x, y)[3] > 0) {
				if (first < 0)
					first = x;
				last = x;
			}
		if (first >= 0)
			band[size_t(y) * w + first] = band[size_t(y) * w + last] = 1;
	}
	for (int x = 0; x < w; x++) {
		int first = -1, last = -1;
		for (int y = 0; y < h; y++)
			if (a.at(x, y)[3] > 0) {
				if (first < 0)
					first = y;
				last = y;
			}
		if (first >= 0)
			band[size_t(first) * w + x] = band[size_t(last) * w + x] = 1;
	}
	int nBand = 0, nDark = 0;
	std::vector<int> rs, gs, bs;
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			if (band[size_t(y) * w + x]) {
				nBand++;
				if (dark(x, y)) {
					nDark++;
					const uint8_t* p = a.at(x, y);
					rs.push_back(p[0]), gs.push_back(p[1]), bs.push_back(p[2]);
				}
			}
	if (nBand == 0 || nDark < 0.8 * nBand)
		return;
	auto median = [](std::vector<int> v) {
		std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
		return v[v.size() / 2];
	};
	const int ref[3] = {median(rs), median(gs), median(bs)};
	auto near = [&](int x, int y) {
		const uint8_t* p = a.at(x, y);
		return dark(x, y) && std::abs(p[0] - ref[0]) + std::abs(p[1] - ref[1]) + std::abs(p[2] - ref[2]) < 45;
	};
	std::vector<uint8_t> seen(size_t(w) * h, 0);
	std::vector<std::pair<int, int>> stack;
	for (int x = 0; x < w; x++)
		stack.push_back({x, 0}), stack.push_back({x, h - 1});
	for (int y = 0; y < h; y++)
		stack.push_back({0, y}), stack.push_back({w - 1, y});
	while (!stack.empty()) {
		auto [x, y] = stack.back();
		stack.pop_back();
		if (x < 0 || y < 0 || x >= w || y >= h || seen[size_t(y) * w + x])
			continue;
		if (!(near(x, y) || a.at(x, y)[3] == 0))
			continue;
		seen[size_t(y) * w + x] = 1;
		stack.push_back({x + 1, y}), stack.push_back({x - 1, y}), stack.push_back({x, y + 1}), stack.push_back({x, y - 1});
	}
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			if (seen[size_t(y) * w + x] && near(x, y)) {
				uint8_t* p = a.at(x, y);
				p[0] = p[1] = p[2] = p[3] = 0;
			}
}

std::vector<Rgba> unboxed(const std::string& name) {
	std::vector<Rgba> frames = gameSprite(name);
	for (Rgba& f : frames)
		unbox(f);
	return frames;
}

} // namespace

static Register a03a("a03a", [] { return unboxed("a03a"); }, true);

} // namespace MadeArt
