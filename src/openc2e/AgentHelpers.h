/*
 *  AgentHelpers.h
 *  openc2e
 *
 *  Created by Alyssa Milburn on Sun Jul 23 2006.
 *  Copyright (c) 2006 Alyssa Milburn. All rights reserved.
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

#ifndef AGENTHELPERS_H
#define AGENTHELPERS_H

#include <memory>
#include <string>
#include <utility>
#include <vector>

class Agent;
class AgentRef;
class MetaRoom;
class Room;

bool agentIsVisible(Agent* seeing, Agent* a, float ownerx, float ownery, MetaRoom* ownermeta, std::shared_ptr<Room> ownerroom);
bool agentIsVisible(Agent* seeing, Agent* dest);
bool agentPartlyVisible(Agent* seeing, Agent* dest); // any part of it, not only its centre
// the same, seen from a given point (a creature's eyes)
bool agentPartlyVisible(Agent* seeing, Agent* dest, float ownerx, float ownery);
std::vector<std::shared_ptr<Agent> > getVisibleList(Agent* seeing, unsigned char family, unsigned char genus, unsigned short species);

bool agentsTouching(Agent* first, Agent* second);
std::shared_ptr<Room> roomContainingAgent(AgentRef agent);

// how nourishing an object's eat script makes it smell, 0-1
float edibleScent(Agent* a);
float edibleNow(Agent* a);

// What one of an object's scripts gives creatures through its stimuli, read
// from the script's own text (the Ecology Kit's Analyse page): each STIM with
// its chemicals and amounts, who receives it, and whether it is given only
// in some pose or under another condition.
struct ScriptStimulus {
	char how = 'w'; // 'w' STIM WRIT (one creature), 's' SHOU (all who hear), 'g' SIGN (all who see), 't' TACT (all touching)
	int pose = -1; // given only in this pose (inside "doif pose eq N"), else -1
	bool conditional = false; // inside some other condition
	bool varies = false; // a chemical or amount that is not a plain number
	int n = 0; // chemicals given (up to 4)
	int chem[4] = {};
	int amount[4] = {};
};
std::vector<ScriptStimulus> scriptStimuli(Agent* a, unsigned short event);
std::vector<ScriptStimulus> stimuliOf(const class script& sc);
// a COB's script text, by event (-1: the injection script)
std::vector<std::pair<int, ScriptStimulus>> stimuliInText(const std::string& text);

#endif

/* vim: set noet: */
