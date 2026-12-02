#pragma once

// Zeetures' own weather (owner, 2026-11-27; reports/Weather proposal.md in
// the project folder). A weather spell is chosen for the whole world every
// so often, by the season's odds: clear, light showers, showers,
// thunderstorms (in summer sometimes with hail), torrential rain, fog, a
// cold snap with snow, a heatwave, or a wind storm. It draws all its own
// pictures (owner: "none of the stock weather sprites"): clouds across the
// sky on top of everything, thinner and paler the milder the weather; rain,
// hail and snow falling through open air to the first real surface; fog
// banks; blowing dust and leaves; and lightning, from the storm clouds, with
// Zeetures' strike effects on creatures. On by default; Preferences > World
// turns it off (saved with the world), which brings back Creatures 2's own
// clouds, rain and storms.
//
// Where weather can be is worked out once per background: from the rooms
// (their floors, ceilings, doors and water) and the background picture (a
// bridge's planks along its floor line), with a few outlines traced from
// Eden's background (the volcano's crater, the seas' surfaces, walkways the
// picture test misses), used only on a world with Eden's map.

#include <iosfwd>
#include <sstream>
#include <string>

class MetaRoom;
class RenderTarget;
class Room;
class Agent;

namespace Weather {

enum Spell {
	CLEAR,
	LIGHT_SHOWERS,
	SHOWERS,
	THUNDERSTORM,
	TORRENTIAL,
	FOG,
	SNOW,
	HEATWAVE,
	WINDSTORM,
	SPELL_COUNT
};

// the new weather in use in this world (Preferences > World; on unless
// turned off; OPENC2E_WEATHER=0 for the old weather)
bool on();
void setOn(bool on);

// the spell now, its name ("Thunderstorm"), and whether this one brings
// hail (a summer thunderstorm, now and then)
Spell spell();
const char* spellName(int spell);
bool hail();
// how long the spell has left, in world ticks
unsigned int ticksLeft();
// the player's choice from Preferences: this spell now, for a while
void setSpell(Spell s);

void reset(); // at each world load, before the save is read
void tick(); // each world tick

// draws the weather over the world just drawn (after every object, before
// the hand, speech bubbles and the light of the day), the view's top left
// corner at world (adjustx, adjusty)
void draw(RenderTarget* surface, MetaRoom* m, int adjustx, int adjusty);

// the flash floods, drawn among the objects (World::drawWorld): over
// creatures and the waterwheels, under the scenery drawn in front of them
// from FLOOD_PLANE up (a cave's front rock, a stream bed's earth; owner,
// 2026-11-28: "the overlay ... should rest behind the front rock layer");
// draw() leaves them out when this has drawn them this frame
const unsigned int FLOOD_PLANE = 8001;
void drawFloodLayer(RenderTarget* surface, MetaRoom* m, int adjustx, int adjusty);

// the heatwave's shimmer: whether the world should be drawn off-screen so
// it can be (Engine::drawWorld), and the copy onto the window with the air
// over the open ground wavering (the world drawn 1:1 into `world`, the view's
// top left corner at world camx, camy, scaled by zoom)
bool shimmering();
void shimmer(RenderTarget* window, RenderTarget* world, float zoom, int camx, int camy);

// ---- the weather's effects on creatures (WeatherCreatures.cpp; owner,
// 2026-11-27: "build those weather effects on creatures") ----
// how far in the spell is (0 to 1), and the world tick it ends
float mixNow();
unsigned int spellEnds();
// under the open sky there (rain, hail and snow reach it)
bool openSky(float wx, float wy);
// the share of a room under the open sky (0-1)
float roomOpenness(Room* r);
// each world tick: wetting and drying, cold, heat, hail, storms, huddling
void tickCreatures();
// how wet a creature is (0-1), and how it looks for it: 0 dry, 1 damp, 2
// soaked (drawn darker: SkeletalCreature)
float wetness(Agent* creature);
int wetLook(Agent* creature);
// the room's pull toward the weather's warmth or cold (World::tickClimate):
// true and a target and a share of the gap a step, or false
bool climatePull(Room* r, float& target, float& pull);
// the weather's effect on a creature's walking pace (heat, and walking into
// or with the wind), and on how far it sees (fog)
float paceFactor(Agent* creature, bool east);
float sightFactor(Agent* creature);

// weather stage 2: how deep flash-flood water stands at a world point (0
// where there is none): a dip in the open ground that torrential rain has
// filled, where creatures wade
float floodDepthAt(float x, float y);

void save(std::ostream& out);
bool readLine(const std::string& key, std::istringstream& line);

} // namespace Weather
