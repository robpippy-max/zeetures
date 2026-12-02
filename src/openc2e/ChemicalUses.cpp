// Developer aid (owner, 2026-11-29: name the chemicals the game leaves
// unnamed): OPENC2E_DUMP_CHEMICALS=FILE writes, one line each, every use of
// every chemical: in each genome's receptors, emitters, reactions, half-lives,
// starting amounts and stimulus genes (with the gene's and its organ's titles
// from the genome's notes), and in every installed script's stimuli.
// Tab-separated: chemical, source, kind, detail.

#include "ChemicalUses.h"

#include "AgentHelpers.h"
#include "Catalogue.h"
#include "PathResolver.h"
#include "Scriptorium.h"
#include "World.h"
#include "caosScript.h"
#include "common/io/FileReader.h"
#include "fileformats/genomeFile.h"

#include <fmt/format.h>
#include <fstream>
#include <string>

namespace {

std::string locus(bool receptor, int o, int t, int l) {
	if (o == 0)
		return fmt::format("brain lobe {} locus {}", t, l);
	if (o == 1) {
		static const char* senses[] = {"constant", "asleep", "air coldness", "air hotness", "light level", "crowdedness", "radiation", "time of day", "season", "air quality", "upslope", "downslope", "headwind", "tailwind"};
		static const char* invol[] = {"flinch", "lay egg", "sneeze", "cough", "shiver", "sleep", "fall over", "die"};
		static const char* drives[] = {"pain", "need for pleasure", "hunger", "coldness", "hotness", "tiredness", "sleepiness", "loneliness", "crowdedness", "fear", "boredom", "anger", "sex drive", "injury", "suffocation", "thirst", "stress"};
		switch (t) {
			case 0: return receptor ? fmt::format("life stage {}", l) : (l == 0 ? "muscle energy" : fmt::format("somatic {}", l));
			case 1: return fmt::format("floating locus {}", l);
			case 2: return receptor ? (l == 0 ? "fertile" : l == 1 ? "receptive" : fmt::format("reproductive {}", l)) : (l == 0 ? "fertile" : l == 1 ? "pregnant" : fmt::format("reproductive {}", l));
			case 3: return l == 0 ? "die (immune)" : fmt::format("immune {}", l);
			case 4:
				if (receptor)
					return l < 8 ? fmt::format("involuntary: {}", invol[l]) : l < 24 ? fmt::format("gait {}", l - 8) : fmt::format("sensorimotor {}", l);
				return l < 14 ? fmt::format("sense: {}", senses[l]) : fmt::format("sensorimotor {}", l);
			case 5: return l < 17 ? fmt::format("drive: {}", drives[l]) : fmt::format("drive {}", l);
		}
		return fmt::format("creature {} {}", t, l);
	}
	if (o == 2) {
		static const char* organ[] = {"clock rate", "damage rate", "life force", "biotick start", "atp damage"};
		return fmt::format("its organ: {}", l < 5 ? organ[l] : fmt::format("locus {}", l));
	}
	return fmt::format("organ {} tissue {} locus {}", o, t, l);
}

struct Out {
	std::ofstream f;
	void line(int chem, const std::string& source, const char* kind, const std::string& detail) {
		if (chem > 0)
			f << chem << '\t' << source << '\t' << kind << '\t' << detail << '\n';
	}
};

// (the genes after an organ gene belong to that organ, until the next)
void genes(Out& out, const std::string& src, const std::vector<std::unique_ptr<gene>>& list) {
	std::string organ;
	int organs = 0;
	for (auto& gp : list) {
		gene* g = gp.get();
		std::string title = g->note.description;
		std::string where = src + (organ.empty() ? "" : " [" + organ + "]") + (title.empty() ? "" : " \"" + title + "\"");
		if (dynamic_cast<organGene*>(g)) {
			organ = fmt::format("organ {}{}", ++organs, title.empty() ? "" : ": " + title);
		} else if (auto* r = dynamic_cast<bioReceptorGene*>(g)) {
			out.line(r->chemical, where, "receptor", fmt::format("{} (threshold {} nominal {} gain {})", locus(true, r->organ, r->tissue, r->locus), r->threshold, r->nominal, r->gain));
		} else if (auto* e = dynamic_cast<bioEmitterGene*>(g)) {
			out.line(e->chemical, where, "emitter", fmt::format("{} (threshold {} rate {} gain {})", locus(false, e->organ, e->tissue, e->locus), e->threshold, e->rate, e->gain));
		} else if (auto* x = dynamic_cast<bioReactionGene*>(g)) {
			std::string f = fmt::format("{}*[{}] + {}*[{}] -> {}*[{}] + {}*[{}] rate {}", x->quantity[0], x->reactant[0], x->quantity[1], x->reactant[1], x->quantity[2], x->reactant[2], x->quantity[3], x->reactant[3], x->rate);
			for (int k = 0; k < 4; k++)
				out.line(x->reactant[k], where, k < 2 ? "reactant" : "product", f);
		} else if (auto* h = dynamic_cast<bioHalfLivesGene*>(g)) {
			for (int c = 1; c < 256; c++)
				out.line(c, src, "half-life", std::to_string(h->halflives[c]));
		} else if (auto* ic = dynamic_cast<bioInitialConcentrationGene*>(g)) {
			out.line(ic->chemical, where, "initial", std::to_string(ic->quantity));
		} else if (auto* st = dynamic_cast<creatureStimulusGene*>(g)) {
			for (int k = 0; k < 4; k++)
				out.line(st->drives[k], where, "stimulus gene", fmt::format("stimulus {} gives {}", st->stim, st->amounts[k]));
		}
	}
}

} // namespace

void DumpChemicalUses(const std::string& path) {
	Out out;
	out.f.open(path);
	if (!out.f)
		return;
	for (auto& file : findGeneticsFiles("*.gen")) {
		std::string name = file.filename().string();
		if (!name.empty() && (name[0] == 'z' || name[0] == 'Z'))
			continue; // (children the world made: crosses of the others)
		genomeFile genome;
		try {
			FileReader r(file);
			r >> genome;
			auto notes = file;
			notes.replace_extension(".gno");
			if (std::filesystem::exists(notes)) {
				FileReader rn(notes);
				genome.readNotes(rn);
			}
		} catch (std::exception& e) {
			fmt::print("* DUMP CHEMICALS: {} unreadable: {}\n", name, e.what());
			continue;
		}
		genes(out, "genome " + name, genome.genes);
	}
	world.scriptorium->forEachScript([&](const script& sc) {
		std::string who = catalogue.getAgentName(sc.fmly, sc.gnus, sc.spcs);
		std::string src = fmt::format("script {} {} {} {}{}", sc.fmly, sc.gnus, sc.spcs, sc.scrp, who.empty() ? "" : " (" + who + ")");
		for (auto& st : stimuliOf(sc))
			for (int k = 0; k < st.n; k++)
				out.line(st.chem[k], src, "script stimulus", fmt::format("{} {}{}", st.how, st.amount[k], st.pose >= 0 ? " in a pose" : st.conditional ? " sometimes" : ""));
	});
	fmt::print("* DUMP CHEMICALS: written to {}\n", path);
}
