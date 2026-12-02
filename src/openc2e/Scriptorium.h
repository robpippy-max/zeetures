/*
 *  Scriptorium.h
 *  openc2e
 *
 *  Created by Alyssa Milburn on Wed 10 Nov 2004.
 *  Copyright (c) 2004-2006 Alyssa Milburn. All rights reserved.
 *  Copyright (c) 2005 Bryan Donlan. All rights reserved.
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

#ifndef _SCRIPTORIUM_H
#define _SCRIPTORIUM_H

#include "serfwd.h"

#include <map>
#include <ostream>
#include <memory>
#include <functional>
#include <string>

class script;

class Scriptorium {
  protected:
	FRIEND_SERIALIZE(Scriptorium)
	// unsigned int = combined family/genus/species
	// unsigned short = event id
	std::map<unsigned int, std::map<unsigned short, std::shared_ptr<script> > > scripts;

	std::map<unsigned short, std::shared_ptr<script> >& getScripts(unsigned int value) { return scripts[value]; }
	unsigned int calculateValue(unsigned char family, unsigned char genus, unsigned short species);

  public:
	void addScript(unsigned char family, unsigned char genus, unsigned short species, unsigned short event, std::shared_ptr<script> s);
	void delScript(unsigned char family, unsigned char genus, unsigned short species, unsigned short event);
	std::shared_ptr<script> getScript(unsigned char family, unsigned char genus, unsigned short species, unsigned short event);
	// whether this kind of agent (or its genus) has a script for the event
	// itself, not one inherited from its family or from every agent
	bool hasOwnScript(unsigned char family, unsigned char genus, unsigned short species, unsigned short event) const;

	// Developer aid: write every script's classifier, event and source text.
	void dumpScripts(std::ostream& out);
	// every script's source text in turn, and how many scripts there are
	// (for scanning what the installed scripts can do)
	void forEachCode(const std::function<void(const std::string&)>& f) const;
	void forEachScript(const std::function<void(const script&)>& f) const;
	size_t scriptCount() const;
};

#endif
/* vim: set noet: */
