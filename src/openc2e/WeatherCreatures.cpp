// Zeetures' weather's effects on creatures (owner, 2026-11-27: "build those
// weather effects on creatures", and "any time a creature gets wet ... they
// should be made a little darker temporarily--as though they are soaked--and
// they feel those same effects as in rain, until they get to a dry place for
// some period of time"; reports/Weather proposal.md, "What creatures do about
// it"). All mild, all scaled by how far in the spell is.
//
// - Wet: a creature in the rain under the open sky soaks through over 10-30 s
//   (the heavier the rain, the faster), and in water (seas, pools: rooms of
//   type 2) at once, wherever it is, with Zeetures weather on or off. While
//   wet it feels the cold a little (Coldness Increase) and is drawn darker
//   (damp, then soaked: SkeletalCreature). Out of the wet it stays soaked for
//   30 s, then dries over about 90 s: two minutes in all, twice as fast
//   somewhere warm and three times in a heatwave's open air, half as fast in
//   the cold.
// - Shelter: rooms under the open sky in rain, hail or snow give off a "rain"
//   scent that creatures awake move away from (pheromones.txt), toward rooms
//   with a roof; with the cold and the hail they learn which places keep the
//   weather off.
// - The air: in snow, rooms under the open sky really cool (they are pulled
//   toward 20, freezing: World::tickClimate), in a heatwave they heat
//   (toward 215), in rain they cool a little (80), in fog a touch (90); the
//   creatures' own genes feel it through their senses of cold and heat.
// - Hail stings creatures out in it (Pain Increase).
// - A thunderstorm frightens creatures out in it or in open rooms (Fear
//   Increase), the reactive more, the bold less.
// - A heatwave makes creatures out in it thirsty (Thirst Increase), and
//   slower; a wind storm slows a creature walking into it (west, as it blows
//   east) and helps one walking with it, and unsettles the reactive.
// - Snow: a creature caught out in the cold of a snow spell (in its open air,
//   or in a room under 50) seeks warmth for the rest of the spell: other
//   creatures close by bother it less (Crowded Decrease).
// - Fog: creatures in its open air see half as far at its thickest.
//
// Chemical numbers are C2's (the Science Kit's): 18 Pain Increase, 21 Coldness
// Increase, 27 Fear Increase, 33 Thirst Increase, 43 Crowded Decrease.

#include "Weather.h"

#include "Agent.h"
#include "Engine.h"
#include "Map.h"
#include "Room.h"
#include "World.h"
#include "creatures/CreatureAgent.h"
#include "creatures/Pheromones.h"
#include "creatures/SkeletalCreature.h"
#include "creatures/Temperament.h"
#include "creatures/oldCreature.h"

#include <algorithm>
#include <cstdlib>
#include <fmt/core.h>
#include <cmath>
#include <map>

namespace Weather {

namespace {

struct Wet {
	float w = 0; // how wet (0-1)
	float dryFor = 0; // seconds out of the wet
	int look = 0; // as drawn: 0 dry, 1 damp, 2 soaked
	unsigned int huddleUntil = 0; // world tick: seeking warmth (snow) until
	unsigned int seen = 0; // world tick last looked at
};
std::map<unsigned int, Wet> s_wet; // by UNID

void addChem(oldCreature* c, int chem, float amount) {
	if (amount <= 0)
		return;
	c->addChemical((unsigned char)chem, (unsigned char)std::clamp((int)std::lround(amount), 0, 255));
}

// how hard it rains (0-1) in a spell at its height
float rainOf(int s) {
	switch (s) {
		case LIGHT_SHOWERS: return 0.3f;
		case SHOWERS: return 0.6f;
		case THUNDERSTORM: return 0.85f;
		case TORRENTIAL: return 1.0f;
		default: return 0.0f;
	}
}

oldCreature* oldOf(Agent* a) {
	auto* ca = dynamic_cast<CreatureAgent*>(a);
	return ca ? dynamic_cast<oldCreature*>(ca->getCreature()) : nullptr;
}

} // namespace

void tickCreatures() {
	if (engine.version != 2 || !world.map || world.tickcount % 10 != 3)
		return;
	const unsigned int now = std::max(1u, world.worldtickcount);
	const bool weatherOn = on();
	const int s = weatherOn ? (int)spell() : CLEAR;
	const float mix = weatherOn ? mixNow() : 0.0f;
	const float rain = rainOf(s) * mix;
	const bool hailing = s == THUNDERSTORM && hail() && mix > 0.2f;

	// shelter: the rain's scent in rooms under the open sky
	{
		std::vector<Pheromones::PlaceEmission> rainScent;
		const float wet = std::max({rain, s == SNOW ? 0.6f * mix : 0.0f, hailing ? mix : 0.0f});
		if (wet > 0.05f)
			for (auto& r : world.map->getRooms()) {
				if (!r || r->type == 2)
					continue;
				const float open = roomOpenness(r.get());
				if (open < 0.25f)
					continue;
				rainScent.push_back({"rain", (r->x_left + r->x_right) / 2.0f, (r->y_left_ceiling + r->y_left_floor) / 2.0f, wet * open});
			}
		Pheromones::setWeatherEmissions(rainScent);
	}

	// each creature
	std::vector<Agent*> creatures;
	for (auto& a : world.agents)
		if (a && !a->isDying())
			if (oldCreature* c = oldOf(a.get()); c && c->isAlive())
				creatures.push_back(a.get());
	for (Agent* ag : creatures) {
		oldCreature* c = oldOf(ag);
		const float cx = ag->x + ag->getWidth() / 2.0f, head = ag->y + 6.0f, mid = ag->y + ag->getHeight() / 2.0f;
		const bool exposed = openSky(cx, head);
		std::shared_ptr<Room> room = world.map->roomAt(cx, mid);
		const bool inWater = room && room->type == 2;
		const int temp = room ? room->temp : 105;
		Wet& W = s_wet[ag->getUNID()];
		W.seen = now;

		// getting wet, staying wet, drying out
		if (inWater) {
			W.w = 1;
			W.dryFor = 0;
		} else if (exposed && (rain > 0.05f || hailing)) {
			W.w = std::min(1.0f, W.w + 0.12f * std::max(rain, 0.3f));
			W.dryFor = 0;
		} else {
			W.dryFor += 1;
			if (W.dryFor > 30 && W.w > 0) {
				float rate = 1.0f / 90.0f;
				if (s == HEATWAVE && exposed)
					rate *= 1.0f + 2.0f * mix;
				else if (temp > 140)
					rate *= 2.0f;
				else if (temp < 50)
					rate *= 0.5f;
				W.w = std::max(0.0f, W.w - rate);
			}
		}
		if (W.w > 0.05f)
			addChem(c, 21, 4.0f * W.w); // the cold of being wet
		const int look = W.w > 0.6f ? 2 : W.w > 0.2f ? 1 : 0;
		if (look != W.look) {
			W.look = look;
			if (auto* sc = dynamic_cast<SkeletalCreature*>(ag))
				sc->skeletonInit(); // (drawn again, darker or not)
		}

		if (!weatherOn || mix < 0.05f)
			continue;
		const float zR = c->temperament.z[REACTIVITY], zB = c->temperament.z[BOLDNESS];
		const bool openRoom = room && roomOpenness(room.get()) > 0.3f;
		if (hailing && exposed)
			addChem(c, 18, 8.0f * mix); // hail stings
		if (s == THUNDERSTORM && (exposed || openRoom))
			addChem(c, 27, 3.0f * mix * std::exp(0.35f * zR - 0.3f * zB)); // the storm frightens
		if (s == HEATWAVE && exposed)
			addChem(c, 33, 3.0f * mix); // thirsty in the heat
		if (s == WINDSTORM && exposed && zR > 0.5f)
			addChem(c, 27, 1.5f * mix * zR); // the wind unsettles the reactive
		// snow: caught in its cold, it seeks warmth for the rest of the spell
		if (s == SNOW && mix > 0.2f && (exposed || temp < 50))
			W.huddleUntil = spellEnds() + 300;
	}
	// huddling: others close by bother it less
	for (Agent* ag : creatures) {
		Wet& W = s_wet[ag->getUNID()];
		if (now >= W.huddleUntil)
			continue;
		const float cx = ag->x + ag->getWidth() / 2.0f, cy = ag->y + ag->getHeight() / 2.0f;
		for (Agent* other : creatures)
			if (other != ag && std::hypot(other->x + other->getWidth() / 2.0f - cx, other->y + other->getHeight() / 2.0f - cy) < 150.0f) {
				addChem(oldOf(ag), 43, 8.0f);
				break;
			}
	}
	// developer aid: OPENC2E_WATCH_WEATHER prints, every 30 s, how many
	// creatures are damp and soaked, and the warmest and coldest rooms
	// under the open sky
	static const bool watch = getenv("OPENC2E_WATCH_WEATHER") != nullptr;
	if (watch && world.tickcount % 300 == 3) {
		int damp = 0, soaked = 0;
		for (auto& [u, w] : s_wet)
			damp += w.look == 1, soaked += w.look == 2;
		int lo = 255, hi = 0;
		for (auto& r : world.map->getRooms())
			if (r && r->type != 2 && roomOpenness(r.get()) > 0.5f)
				lo = std::min(lo, r->temp), hi = std::max(hi, r->temp);
		fmt::print("* WATCH WEATHER t{} {} creatures: {} damp, {} soaked; open rooms {}-{}\n", world.tickcount, creatures.size(), damp, soaked, lo, hi);
	}
	// (gone creatures forgotten)
	if (world.tickcount % 600 == 3)
		for (auto it = s_wet.begin(); it != s_wet.end();)
			it = now - it->second.seen > 600 ? s_wet.erase(it) : std::next(it);
}

float wetness(Agent* creature) {
	auto it = creature ? s_wet.find(creature->getUNID()) : s_wet.end();
	return it == s_wet.end() ? 0.0f : it->second.w;
}

int wetLook(Agent* creature) {
	auto it = creature ? s_wet.find(creature->getUNID()) : s_wet.end();
	return it == s_wet.end() ? 0 : it->second.look;
}

bool climatePull(Room* r, float& target, float& pull) {
	if (engine.version != 2 || !r || !on() || r->type == 2)
		return false;
	const int s = (int)spell();
	const float mix = mixNow();
	if (mix < 0.02f)
		return false;
	const float open = roomOpenness(r);
	if (open < 0.05f)
		return false;
	switch (s) {
		case SNOW: target = 20, pull = 0.35f * mix * open; return true;
		case HEATWAVE: target = 215, pull = 0.25f * mix * open; return true;
		case FOG: target = 90, pull = 0.05f * mix * open; return true;
		default:
			if (const float rain = rainOf(s); rain > 0) {
				target = 80, pull = 0.1f * rain * mix * open;
				return true;
			}
			return false;
	}
}

float paceFactor(Agent* creature, bool east) {
	if (engine.version != 2 || !creature || !on())
		return 1.0f;
	const int s = (int)spell();
	if (s != HEATWAVE && s != WINDSTORM)
		return 1.0f;
	const float mix = mixNow();
	const float cx = creature->x + creature->getWidth() / 2.0f, head = creature->y + 6.0f;
	const bool exposed = openSky(cx, head);
	if (s == HEATWAVE) {
		std::shared_ptr<Room> room = world.map->roomAt(cx, creature->y + creature->getHeight() / 2.0f);
		return exposed || (room && room->temp > 170) ? 1.0f - 0.3f * mix : 1.0f;
	}
	if (!exposed)
		return 1.0f;
	return east ? 1.0f + 0.15f * mix : 1.0f - 0.3f * mix;
}

float sightFactor(Agent* creature) {
	if (engine.version != 2 || !creature || !on() || spell() != FOG)
		return 1.0f;
	const float cx = creature->x + creature->getWidth() / 2.0f, mid = creature->y + creature->getHeight() / 2.0f;
	std::shared_ptr<Room> room = world.map->roomAt(cx, mid);
	if (!openSky(cx, mid) && !(room && roomOpenness(room.get()) > 0.3f))
		return 1.0f;
	return 1.0f - 0.5f * mixNow();
}

} // namespace Weather
