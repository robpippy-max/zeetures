#include "ChemicalNamesManager.h"

#include "Catalogue.h"
#include "Engine.h"
#include "PathResolver.h"
#include "World.h"
#include "common/Ranges.h"
#include "common/trim.h"
#include "fileformats/strFile.h"
#include "fileformats/verticalbarFile.h"

#include <fmt/core.h>

ChemicalNamesManager::ChemicalNamesManager() = default;
ChemicalNamesManager::~ChemicalNamesManager() = default;

const std::vector<std::string>& ChemicalNamesManager::getChemicalNames() {
	if (!chemical_names_loaded) {
		if (engine.version < 3) {
			// c1/c2 are easy; c2e wants scary catalogue stuff.
			chemical_names = ReadStrFile(findMainDirectoryFile("allchemicals.str"));
		} else {
			if (catalogue.hasTag("chemical_names")) {
				// c2e has chemical names in a catalogue file
				// TODO: there's some really dumb issues here, like chem 90 being '90' instead of 'Wounded' in c3/ds
				// TODO: one possibility is that C3 has a short_chemical_names tag without this kind of stupidity..
				chemical_names = catalogue.getTag("chemical_names");
			}
		}
		chemical_names_loaded = true;
	}
	if (chemical_names.size() < 256) {
		chemical_names.resize(256);
	}
	// Zeetures (owner, 2026-11-29): names for the slots Creatures 2 leaves
	// blank, which its own creatures never use but some breed packs do: as
	// the packs name them (the Canny Norns' list: SeaASH and the drive
	// echoes; the Kai Norns': broodiness and milk), or as their use shows
	// (65 and 149, which no pack names). Help: "The unnamed chemicals".
	static const std::pair<int, const char*> unnamed[] = {
		{65, "Food Reserve"}, {132, "SeaASH"}, {149, "Stray Signal"},
		{192, "Broodiness Increase"}, {193, "Broodiness Decrease"}, {194, "Milk"}, {195, "Milk Byproducts"},
		{196, "Maternal Pheromone"}, {197, "Broodiness Echo"}, {198, "Oxytocin"}, {199, "Broodiness"},
		{200, "Pain Echo"}, {201, "Need for Pleasure Echo"}, {202, "Hunger Echo"}, {203, "Coldness Echo"},
		{204, "Hotness Echo"}, {205, "Tiredness Echo"}, {206, "Sleepiness Echo"}, {207, "Loneliness Echo"},
		{208, "Crowded Echo"}, {209, "Fear Echo"}, {210, "Boredom Echo"}, {211, "Anger Echo"},
		{212, "Sex Drive Echo"}, {213, "Injury Echo"}, {214, "Suffocation Echo"}, {215, "Thirst Echo"},
		{216, "Stress Echo"}};
	if (engine.version == 2)
		for (auto& [i, name] : unnamed)
			if (trim(chemical_names[i]).empty())
				chemical_names[i] = name;
	for (auto i : irange(256)) {
		chemical_names[i] = trim(chemical_names[i]);
		if (chemical_names[i].empty()) {
			chemical_names[i] = fmt::format("<{}>", i);
		}
	}
	return chemical_names;
}

const std::vector<std::pair<std::string, std::vector<int>>>& ChemicalNamesManager::getChemicalGroups() {
	if (!chemical_groups_loaded) {
		chemical_groups.emplace_back("All", into_vector(irange(256)));

		if (engine.version == 2) {
			// c2 has a ChemGroups file with useful data.
			auto lines = ReadVerticalBarSeparatedValuesFile(findMainDirectoryFile("Applet Data/ChemGroups"));

			std::vector<std::pair<std::string, std::vector<int>>> chemgroups;
			for (auto l : lines) {
				std::string groupname = l[0];
				std::vector<int> chemids;
				for (auto i = l.begin() + 1; i != l.end(); ++i) {
					chemids.push_back(std::stoi(*i));
				}
				chemical_groups.emplace_back(groupname, chemids);
			}

		} else if (catalogue.hasTag("chemical graphing groups")) {
			// Creatures 3 has groups in the catalogue file
			const auto& groupnames = catalogue.getTag("chemical graphing groups");
			for (auto it : enumerate(groupnames)) {
				std::vector<int> chemids;
				std::string tagname = fmt::format("chemical graphing group {}", it.first + 1);
				if (catalogue.hasTag(tagname)) {
					const auto& chemids_tag = catalogue.getTag(tagname);
					for (auto c : chemids_tag) {
						int chem = std::stoi(c);
						if (chem != 0) {
							chemids.push_back(chem);
						}
					}
				}
				chemical_groups.emplace_back(it.second, chemids);
			}
		}

		chemical_groups_loaded = true;
	}
	return chemical_groups;
}