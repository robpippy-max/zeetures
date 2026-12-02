/*
 *  World.h
 *  openc2e
 *
 *  Created by Alyssa Milburn on Tue May 25 2004.
 *  Copyright (c) 2004 Alyssa Milburn. All rights reserved.
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU Lesser General Public
 *  License as published by the Free Software Foundation; either
 *  version 2 of the License, or (at your option) any later version.
 *
 *  This library is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  Lesser General Public License for more details.
 *
 */

#ifndef _WORLD_H
#define _WORLD_H

#include "AgentRef.h"
#include "partzorder.h"
#include "renderablezorder.h"

#include <filesystem>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

class caosValue;
class caosVM;
class CompoundPart;
class genomeFile;
class MainCamera;
class Map;
class historyManager;
class imageManager;
class prayManager;
class renderable;
class RenderTarget;
class Scriptorium;
struct scriptevent;

struct cainfo {
	float gain;
	float loss;
	float diffusion;
};

class World {
  protected:
	class PointerAgent* theHand;
	std::list<scriptevent> scriptqueue;
	// MESG WRT+ with a delay: when each is due (world ticks), and to whom
	std::list<struct DelayedMessage> delayedmessages;

	std::map<int, std::weak_ptr<Agent> > unidmap;
	std::vector<caosVM*> vmpool;

  public:
	size_t vmpool_size() const { return vmpool.size(); }
	bool quitting, saving, paused;

	std::unique_ptr<Map> map;

	std::multiset<CompoundPart*, partzorder> zorder; // sorted from top to bottom
	std::multiset<renderable*, renderablezorder> renders; // sorted from bottom to top
	std::list<std::shared_ptr<Agent> > agents;

	std::map<unsigned int, std::map<unsigned int, cainfo> > carates;
	std::map<std::string, caosValue> variables;

	std::unique_ptr<Scriptorium> scriptorium;
	std::unique_ptr<prayManager> praymanager;
	std::unique_ptr<imageManager> gallery;
	std::unique_ptr<historyManager> history;

	float pace;
	unsigned int race;
	unsigned int ticktime, tickcount;
	unsigned int worldtickcount;
	// C2: rooms with every doorway shut when first checked (sealed pockets of
	// rock in the room map); see World::tick
	bool sealedRoomsKnown = false;
	std::set<unsigned int> sealedAtStart;
	unsigned int timeofday, dayofseason, season, year;
	bool showrooms, autokill, autostop;
	int showScent = -1; // View > Scents: rooms tinted by this scent channel (pheromones.txt), -1 off

	std::vector<unsigned int> groundlevels;

	AgentRef selectedcreature;
	// C1/C2 Pointer toolbar: creatures do not see the hand; a click on a
	// creature shoves it instead of tickling or slapping it
	bool handInvisible = false, handPush = false;
	// the Hatchery's "All creatures fertile" (owner, 2026-11-14); each
	// creature's own Breeder's Kit setting overrides it; saved with the world
	bool allFertile = true;
	// C2: Agent Injector objects added by hand to this world (COB agent
	// names): their scripts are installed again when the world loads
	std::vector<std::string> injectedCobs;
	// their scripts (one CAOS script per entry), saved with the world so the
	// objects keep working without the COB file (owner, 2026-11-10)
	std::map<std::string, std::vector<std::string>> injectedScripts;

	// C1/C2 favorite places (camera bookmarks) from the world file; six slots,
	// unused ones have empty names
	struct FavoritePlace {
		std::string name;
		int x, y;
	};
	std::vector<FavoritePlace> favoriteplaces;
	void selectCreature(std::shared_ptr<Agent> c);
	AgentRef focusagent;
	unsigned int focuspart;
	void setFocus(class CompoundPart* p);

	Agent* agentAt(unsigned int x, unsigned int y, bool obey_all_transparency = true, bool needs_mouseable = false);
	Agent* creatureAt(int x, int y);
	CompoundPart* partAt(unsigned int x, unsigned int y, bool obey_all_transparency = true, bool needs_mouseable = false, bool needs_activateable = false);
	class PointerAgent* hand() {
		return theHand;
	}

	caosVM* getVM(Agent* owner);
	void freeVM(caosVM*);
	// a message for when `ticks` more world ticks have passed (MESG WRT+)
	void queueDelayedMessage(unsigned int ticks, AgentRef agent, AgentRef from, unsigned short scriptno, caosValue p0, caosValue p1);
	void queueScript(unsigned short event, AgentRef agent, AgentRef from, caosValue p0, caosValue p1);

	World();
	~World();
	void init();
	void initCatalogue();
	void shutdown();

	void executeInitScript(std::filesystem::path p);
	void executeInitScriptText(const std::string& name, const std::string& text);
	void executeBootstrap(std::filesystem::path p);
	void executeBootstrap(bool switcher);

	void newMoniker(std::shared_ptr<genomeFile> g, std::string genefile, AgentRef agent);
	std::shared_ptr<genomeFile> loadGenome(const std::string& moniker);
	std::string generateMoniker(std::string basename);

	int findCategory(unsigned char family, unsigned char genus, unsigned short species);

	void tick();
	void tickFoodScent(); // C2: food smell spreading through the room system
	void tickBreathBubbles(); // C2: creatures' breath bubbles rise and pop at the surface
	void tickClimate(); // C2: room temperatures (heat spreading, heat sources)
	void tickPressure(); // C2: air pressure spreading, pressure sources, and the wind it makes
	void tickRadiation(); // C2: radiation spreading from its sources
	void tickNutrients(); // C2: the nutrient cycle (breakdown, seeping downhill, settling)
	void tickDaylight(); // C2: outdoor rooms' light following day and night
	// only_creature: draw no creature but this one, nor anything another
	// creature carries (the Owner's Kit camera)
	// bare (with only_creature): that creature alone on the background, no
	// objects either (birth portraits)
	// what a photo (only_creature) may show besides its creature (owner,
	// 2026-12-01: the Owner's Kit's choices)
	enum PhotoExtras { PHOTO_OTHERS = 1,
		PHOTO_SPEECH = 2,
		PHOTO_THOUGHTS = 4,
		PHOTO_OBJECTS = 8 };
	void drawWorld(class Camera* cam, RenderTarget* surface, bool skip_hand = false, Agent* only_creature = nullptr, bool bare = false, Agent* skip_agent = nullptr, Agent* skip_bubbles_of = nullptr, unsigned int photo_extras = 0);

	int newUNID(Agent* whofor);
	void setUNID(Agent* whofor, int unid);
	void freeUNID(int unid);

	std::shared_ptr<Agent> lookupUNID(int unid);
};

extern World world;
#endif
/* vim: set noet: */
