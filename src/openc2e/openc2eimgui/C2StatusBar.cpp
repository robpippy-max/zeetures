#include "C2StatusBar.h"
#include "creatures/CreatureSpeech.h" // readPlayerSetting
#include "C2KitsInternal.h"

#include "C2Kits.h"
#include "AgentHelpers.h"
#include "Camera.h"
#include "Engine.h"
#include "ImGuiUtils.h"
#include "MetaRoom.h"
#include "Room.h"
#include "World.h"
#include "creatures/CreatureAgent.h"
#include "creatures/oldCreature.h"
#include "EmbeddedFiles.h"
#include "Weather.h"
#include "common/backend/Backend.h"
#include "common/io/SpanReader.h"
#include "fileformats/pngImage.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <imgui.h>
#include <imgui_internal.h>
#include <optional>

using namespace ImGuiUtils;

namespace Openc2eImgui {

static std::optional<int> getTemperatureNearSelectedCreature() {
	if (world.selectedcreature) {
		auto room = roomContainingAgent(world.selectedcreature);
		if (room) {
			return room->temp;
		}
	}
	return {};
}

static std::optional<int> getTemperatureAtCenterOfCamera() {
	auto room = engine.camera->getMetaRoom()->roomAt(engine.camera->getXCentre(), engine.camera->getYCentre());
	if (room) {
		return room->temp;
	}
	return {};
}

static int s_last_c2statusbar_height = 0;

static bool s_show_c2statusbar = true;

bool IsC2StatusBarShown() {
	return s_show_c2statusbar;
}

void SetC2StatusBarShown(bool shown) {
	s_show_c2statusbar = shown;
}

// which parts it shows (Preferences > Status Bar; owner, 2026-11-23):
// "status-bar-hide" in settings.txt lists the hidden ones' keys, joined by
// commas. Minimised kits can be hidden too (owner, 2026-11-23): the
// toolbar's kit buttons still bring each back where it was, on its page.
static const char* const s_part_keys[STATUSBAR_PARTS] = {"season", "time", "temperature", "date", "kits", "notices", "health", "weather"};
static const char* const s_part_names[STATUSBAR_PARTS] = {"Season", "Time of day", "Temperature", "Day and year", "Minimised kits", "Notices", "Selected creature's health", "Weather"};
static int s_parts_hidden = -1; // bits

static int partsHidden() {
	if (s_parts_hidden < 0) {
		s_parts_hidden = 0;
		std::string v = "," + readPlayerSetting("status-bar-hide") + ",";
		for (int i = 0; i < STATUSBAR_PARTS; i++)
			if (v.find(std::string(",") + s_part_keys[i] + ",") != std::string::npos)
				s_parts_hidden |= 1 << i;
	}
	return s_parts_hidden;
}

bool StatusBarPartShown(int part) {
	return !(partsHidden() & (1 << part));
}

void SetStatusBarPartShown(int part, bool shown) {
	int h = partsHidden();
	s_parts_hidden = shown ? (h & ~(1 << part)) : (h | (1 << part));
	std::string v;
	for (int i = 0; i < STATUSBAR_PARTS; i++)
		if (s_parts_hidden & (1 << i))
			v += (v.empty() ? "" : ",") + std::string(s_part_keys[i]);
	writePlayerSetting("status-bar-hide", v.empty() ? "none" : v);
}

const char* StatusBarPartName(int part) {
	return s_part_names[part];
}

int GetC2StatusBarHeight() {
	return s_show_c2statusbar ? s_last_c2statusbar_height : 0;
}

void DrawC2StatusBar() {
	if (!s_show_c2statusbar)
		return;
	ImGuiIO& io = ImGui::GetIO();

	ImGui::SetNextWindowPos(ImGuiUtils::GameWindowPos() + ImVec2(0, io.DisplaySize.y - s_last_c2statusbar_height));
	ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, 0));
	ImGuiUtils::KeepInGameWindow();
	if (ImGui::Begin("Statusbar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoDocking)) {
		static std::array<Texture, 4> s_season_icons_texs;
		if (!s_season_icons_texs[0]) {
			s_season_icons_texs[0] = GetTextureFromExeFile(0x98);
			s_season_icons_texs[1] = GetTextureFromExeFile(0x99);
			s_season_icons_texs[2] = GetTextureFromExeFile(0x9a);
			s_season_icons_texs[3] = GetTextureFromExeFile(0x9b);
		}

		ImGui::GetCurrentWindow()->DC.LayoutType = ImGuiLayoutType_Horizontal;

		// The left end (owner, 2026-11-11): three pictures, each named on
		// hover (the season, the time of day, how warm it is with the
		// temperature), then the day and year as text.
		if (StatusBarPartShown(SB_SEASON) && world.season < s_season_icons_texs.size()) {
			ImGuiUtils::Image(s_season_icons_texs[world.season]);
			// (it looks like weather, but it is C2's picture of the season)
			static const char* const s_season_names[4] = {"Spring", "Summer", "Autumn", "Winter"};
			if (ImGui::IsItemHovered())
				ImGuiUtils::SetTooltip("%s", s_season_names[world.season]);
		}

		static std::array<Texture, 5> s_timeofday_icons_texs;
		if (!s_timeofday_icons_texs[0]) {
			s_timeofday_icons_texs[0] = GetTextureFromExeFile(0xa3);
			s_timeofday_icons_texs[1] = GetTextureFromExeFile(0xc4);
			s_timeofday_icons_texs[2] = GetTextureFromExeFile(0xc2);
			s_timeofday_icons_texs[3] = GetTextureFromExeFile(0xc3);
			s_timeofday_icons_texs[4] = GetTextureFromExeFile(0xc5);
		}
		if (StatusBarPartShown(SB_TIME) && world.timeofday < s_timeofday_icons_texs.size()) {
			ImGuiUtils::Image(s_timeofday_icons_texs[world.timeofday]);
			// (C2 has no names built in; the owner's words)
			static const char* const s_timeofday_names[5] = {"Dawn", "Morning", "Midday", "Dusk", "Night"};
			if (ImGui::IsItemHovered())
				ImGuiUtils::SetTooltip("%s", s_timeofday_names[world.timeofday]);
		}

		// the weather (Zeetures' own, Weather.h; owner, 2026-11-27): a painted
		// strip like the season's, between the time of day and the
		// temperature, naming the weather on hover; not shown while the game's
		// own weather is on. Our own pictures (art/statusbar_weather.py),
		// built into the program.
		static std::vector<Texture> s_weather_texs;
		static bool s_weather_loaded = false;
		if (!s_weather_loaded) {
			s_weather_loaded = true;
			auto bytes = EmbeddedFile("weather.png");
			try {
				if (!bytes.empty()) {
					SpanReader r(bytes);
					for (auto& im : ReadPngFile(r))
						s_weather_texs.push_back(get_backend()->createTextureFromImage(im));
				}
			} catch (std::exception& e) {
				fmt::print("* Status bar: weather pictures: {}\n", e.what());
			}
		}
		if (StatusBarPartShown(SB_WEATHER) && Weather::on() && s_weather_texs.size() >= 10) {
			const int s = (int)Weather::spell();
			const size_t pic = s == Weather::THUNDERSTORM && Weather::hail() ? 9 : (size_t)std::clamp(s, 0, 8);
			ImGuiUtils::Image(s_weather_texs[pic]);
			if (ImGui::IsItemHovered()) {
				std::string name = s == Weather::THUNDERSTORM && Weather::hail() ? "Thunderstorm with hail" : Weather::spellName(s);
				ImGuiUtils::SetTooltip("%s", name.c_str());
			}
		}

		static std::array<Texture, 5> s_temperature_icons_texs;
		if (!s_temperature_icons_texs[0]) {
			s_temperature_icons_texs[0] = GetTextureFromExeFile(0xa4);
			s_temperature_icons_texs[1] = GetTextureFromExeFile(0xa5);
			s_temperature_icons_texs[2] = GetTextureFromExeFile(0xa6);
			s_temperature_icons_texs[3] = GetTextureFromExeFile(0xa7);
			s_temperature_icons_texs[4] = GetTextureFromExeFile(0xa8);
		}

		// prefer the room the selected creature is in
		std::optional<int> temperature = getTemperatureNearSelectedCreature();
		if (!temperature) {
			// then try the room at the center of the camera
			temperature = getTemperatureAtCenterOfCamera();
			if (!temperature) {
				// TODO: c2 seems to try closest room as a last resort?
			}
		}
		if (temperature && StatusBarPartShown(SB_TEMPERATURE)) {
			int temp = temperature.value();
			unsigned int tempiconid = 4;
			if (temp < 255) {
				tempiconid = temp / 64; // boundaries at 64, 128, 192 and 255
			}
			if (tempiconid < s_temperature_icons_texs.size()) {
				ImGuiUtils::Image(s_temperature_icons_texs[tempiconid]);
				// (0 = -15 C = 5 F, 48 = 0 C = 32 F, 255 = 65 C = 149 F)
				int temp_celsius = ((temp * 80) / 255) - 15; // signed: rooms below 0 C are common
				const char* feel = temp_celsius < 0 ? "Freezing" : temp_celsius < 10 ? "Cold" : temp_celsius < 18 ? "Cool" : temp_celsius < 28 ? "Mild" : temp_celsius < 36 ? "Warm" : "Hot";
				std::string number = Openc2eImgui::KitFahrenheit() ? fmt::format("{}°F", (int)std::lround(temp_celsius * 9 / 5.0 + 32)) : fmt::format("{}°C", temp_celsius);
				if (ImGui::IsItemHovered())
					ImGuiUtils::SetTooltip("%s: %s\n(click for %s)", feel, number.c_str(), Openc2eImgui::KitFahrenheit() ? "Celsius" : "Fahrenheit");
				if (ImGui::IsItemClicked())
					Openc2eImgui::KitToggleFahrenheit();
			}
		}

		// the day of the season (openc2e addition, owner 2026-11-11): C2's
		// seasons are four days long
		if (StatusBarPartShown(SB_DATE)) {
			ImGui::Text("Day %u", world.dayofseason % 4 + 1);
			ImGui::Text("Year %03i", world.year); // (no colon: owner, 2026-11-14)
		}

		static std::array<Texture, 6> s_healthicons_texs;
		if (!s_healthicons_texs[0]) {
			s_healthicons_texs[0] = GetTextureFromExeFileWithTransparentTopLeft(0xe8); // disabled (gray)
			s_healthicons_texs[1] = GetTextureFromExeFileWithTransparentTopLeft(0xc7); // 0/4
			s_healthicons_texs[2] = GetTextureFromExeFileWithTransparentTopLeft(0xac); // 1/4
			s_healthicons_texs[3] = GetTextureFromExeFileWithTransparentTopLeft(0xad); // 2/4
			s_healthicons_texs[4] = GetTextureFromExeFileWithTransparentTopLeft(0xab); // 3/4
			s_healthicons_texs[5] = GetTextureFromExeFileWithTransparentTopLeft(0xaa); // 4/4
		}

		static std::array<Texture, 5> s_hearticons_texs;
		if (!s_hearticons_texs[0]) {
			s_hearticons_texs[0] = GetTextureFromExeFileWithTransparentTopLeft(0xe9); // disabled (gray)
			s_hearticons_texs[1] = GetTextureFromExeFileWithTransparentTopLeft(0xae); // large
			s_hearticons_texs[2] = GetTextureFromExeFileWithTransparentTopLeft(0xaf); // medium
			s_hearticons_texs[3] = GetTextureFromExeFileWithTransparentTopLeft(0xb0); // small
			s_hearticons_texs[4] = GetTextureFromExeFileWithTransparentTopLeft(0xe7); // dead (blue)
		}

		// minimized kits, as chips that bring them back
		if (StatusBarPartShown(SB_KITS))
			Openc2eImgui::DrawC2KitChips();

		// births, deaths and pregnancies (newest on the right), then health:
		// the notices get the room the left side and the health leave
		static int s_last_statusbar_rightside_width = 0;
		static float s_last_health_width = 0;
		const float left_end = ImGui::GetCursorPosX();
		ImGui::SetCursorPosX(std::max(left_end, ImGui::GetWindowContentRegionMax().x - s_last_statusbar_rightside_width));
		const int start_x = ImGui::GetCursorPosX();

		if (StatusBarPartShown(SB_NOTICES))
			Openc2eImgui::DrawLifeNotices(ImGui::GetWindowContentRegionMax().x - left_end - s_last_health_width - ImGui::GetStyle().ItemSpacing.x * 2);

		// The bar keeps one height whatever it shows: as tall as its tallest
		// possible part (a chip or notice button, or one of the pictures),
		// held by an empty item at the end.
		float bar_h = ImGui::GetFrameHeight();
		for (const Texture& t : s_healthicons_texs)
			bar_h = std::max(bar_h, (float)t.height);
		for (const Texture& t : s_hearticons_texs)
			bar_h = std::max(bar_h, (float)t.height);
		for (const Texture& t : s_season_icons_texs)
			bar_h = std::max(bar_h, (float)t.height);
		for (const Texture& t : s_timeofday_icons_texs)
			bar_h = std::max(bar_h, (float)t.height);
		for (const Texture& t : s_temperature_icons_texs)
			bar_h = std::max(bar_h, (float)t.height);

		const float health_x = ImGui::GetCursorPosX();
		if (!StatusBarPartShown(SB_HEALTH)) {
			s_last_statusbar_rightside_width = ImGui::GetCursorPosX() - start_x;
			s_last_health_width = 0;
			ImGui::Dummy(ImVec2(0, bar_h));
			s_last_c2statusbar_height = ImGui::GetWindowSize().y;
			ImGui::End();
			return;
		}
		ImGui::Text("Health:");
		// The selected creature's health in C2's pictures (owner, 2026-11-11:
		// make them real and say what they show). The bar, skull to smile,
		// is its weakest organ's strength (what failing kills it), flashing
		// while it is unconscious or an organ is failing; the heart beats,
		// faster with adrenaline, slow while unconscious, blue when dead.
		const char* noone = "Health: choose a creature to see how it is";
		CreatureAgent* ca = world.selectedcreature ? dynamic_cast<CreatureAgent*>(world.selectedcreature.get()) : nullptr;
		oldCreature* c = ca ? dynamic_cast<oldCreature*>(ca->getCreature()) : nullptr;
		if (!c) {
			ImGuiUtils::Image(s_healthicons_texs[0]);
			if (ImGui::IsItemHovered())
				ImGuiUtils::SetTooltip("%s", noone);
			ImGuiUtils::Image(s_hearticons_texs[0]);
			if (ImGui::IsItemHovered())
				ImGuiUtils::SetTooltip("%s", noone);
		} else {
			std::string name = Openc2eImgui::KitCreatureName(world.selectedcreature.get());
			if (c->isAlive()) {
				// the same measure as the kits' (KitOrganHealth)
				float worst = 1.0f, avg = 1.0f;
				if (auto* c2 = dynamic_cast<c2Creature*>(c))
					worst = Openc2eImgui::KitOrganHealth(c2, nullptr, &avg);
				unsigned int bars = (unsigned int)std::clamp((int)std::ceil(worst * 4) - 1, 0, 3);
				bool alarm = c->isUnconscious() || worst < 0.25f;
				bool flashOff = alarm && std::fmod(ImGui::GetTime(), 0.8) < 0.4;
				ImGuiUtils::Image(s_healthicons_texs[flashOff ? 1 : bars + 2]);
				if (ImGui::IsItemHovered())
					ImGuiUtils::SetTooltip("%s's health: its weakest organ is at %.0f%% (all organs %.0f%% on average)%s", name.c_str(), worst * 100, avg * 100,
						c->isUnconscious() ? "\nUnconscious" : worst < 0.25f ? "\nAn organ is failing" : "");
				float adrenaline = c->getChemical(172) / 255.0f;
				float perSecond = c->isUnconscious() ? 0.5f : 1.0f + 1.6f * adrenaline;
				double phase = std::fmod(ImGui::GetTime() * perSecond, 1.0);
				ImGuiUtils::Image(s_hearticons_texs[phase < 0.15 ? 1 : phase < 0.3 ? 2 : 3]); // large, medium, small
				if (ImGui::IsItemHovered())
					ImGuiUtils::SetTooltip("%s's heartbeat: %s, about %.0f a minute", name.c_str(),
						c->isUnconscious() ? "faint" : adrenaline > 0.6f ? "racing" : adrenaline > 0.25f ? "quickened" : "calm", perSecond * 60);
			} else {
				ImGuiUtils::Image(s_healthicons_texs[1]);
				if (ImGui::IsItemHovered())
					ImGuiUtils::SetTooltip("%s has died", name.c_str());
				ImGuiUtils::Image(s_hearticons_texs[4]); // blue heart
				if (ImGui::IsItemHovered())
					ImGuiUtils::SetTooltip("%s has died", name.c_str());
			}
		}

		s_last_statusbar_rightside_width = ImGui::GetCursorPosX() - start_x;
		s_last_health_width = ImGui::GetCursorPosX() - health_x;
		ImGui::Dummy(ImVec2(0, bar_h));

		s_last_c2statusbar_height = ImGui::GetWindowSize().y;
		ImGui::End();
	}
}

} // namespace Openc2eImgui