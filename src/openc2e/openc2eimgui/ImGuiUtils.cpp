#include <cstdarg>
#include <cstdio>
#include "ImGuiUtils.h"

#include "Engine.h"
#include "PathResolver.h"
#include "World.h"
#include "common/backend/Backend.h"
#include "fileformats/ImageUtils.h"
#include "fileformats/peFile.h"

#include <fmt/format.h>
#include <cstring>
#include <imgui.h>
#include <imgui_internal.h>
#include <string>
#include <unordered_map>

namespace ImGuiUtils {

void Image(Texture texture) {
	ImGui::Image(texture.as<ImTextureID>(), ImVec2(texture.width, texture.height));
}

void SetTooltip(const char* fmt, ...) {
	char buf[4096];
	va_list args;
	va_start(args, fmt);
	vsnprintf(buf, sizeof(buf), fmt, args);
	va_end(args);
	ImGui::BeginTooltip();
	ImGui::PushTextWrapPos(ImGui::GetFontSize() * 36.0f);
	ImGui::TextUnformatted(buf);
	ImGui::PopTextWrapPos();
	ImGui::EndTooltip();
}

Texture GetTextureFromExeFile(uint32_t resource) {
	return get_backend()->createTextureFromImage(engine.getExeFile()->getBitmap(resource));
}

Texture GetTextureFromExeFileWithTransparentTopLeft(uint32_t resource) {
	auto image = engine.getExeFile()->getBitmap(resource);
	// TODO: don't make all pixels of this color transparent, only pixels of this
	// color that are connected to the edges of the image
	image.colorkey = ImageUtils::GetPixelColor(image, 0, 0);
	return get_backend()->createTextureFromImage(image);
}

std::vector<Texture> LoadImageWithTransparentTopLeft(const std::string& name) {
	auto path = findMainDirectoryFile(name);
	if (path.empty()) {
		return {};
	}

	MultiImage images = ImageUtils::ReadImage(path);
	std::vector<Texture> textures(images.size());
	for (size_t i = 0; i < images.size(); ++i) {
		images[i].colorkey = ImageUtils::GetPixelColor(images[i], 0, 0);
		textures[i] = get_backend()->createTextureFromImage(images[i]);
	}
	return textures;
}

void DrawTexture(Texture texture, ImVec2 p, float transparency) {
	ImDrawList* drawlist = ImGui::GetWindowDrawList();
	drawlist->AddImage(
		texture.as<ImTextureID>(),
		p,
		p + ImVec2(texture.width, texture.height),
		ImVec2(0, 0),
		ImVec2(1, 1),
		IM_COL32(255, 255, 255, transparency * 255));
}

ImFont* NurseryFont(int size) {
	char want[40];
	snprintf(want, sizeof(want), "nursery %d", size);
	for (ImFont* f : ImGui::GetIO().Fonts->Fonts)
		if (f->ConfigData && strcmp(f->ConfigData->Name, want) == 0)
			return f;
	return nullptr;
}

void DisabledButton(const char* text) {
	ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
	ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
	ImGui::Button(text);
	ImGui::PopItemFlag();
	ImGui::PopStyleVar();
}

bool ImageButton(Texture tex, bool enabled) {
	return ImageButton(TextureRect{tex, 0, 0, tex.width, tex.height}, enabled);
}

bool ImageButtonFit(TextureRect tex, bool enabled, float side) {
	const float pad = 1;
	float k = std::min(1.0f, (side - 2 * pad) / std::max(tex.w, tex.h));
	ImVec2 img(std::round(tex.w * k), std::round(tex.h * k));
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2((side - img.x) / 2, (side - img.y) / 2));
	bool ret = ImageButton(TextureRect{tex.parent, tex.x, tex.y, tex.w, tex.h}, enabled, img);
	ImGui::PopStyleVar();
	return ret;
}

bool ImageButton(TextureRect tex, bool enabled, ImVec2 size) {
	ImVec4 tint(1, 1, 1, 1);
	if (!enabled) {
		ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
		ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
		tint = ImVec4(1, 1, 1, 0.8);
	}

	// ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
	// ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
	bool ret = ImGui::ImageButton(
		fmt::format("{}_{}_{}_{}_{}", tex.parent.as<uintptr_t>(), tex.x, tex.y, tex.w, tex.h).c_str(),
		tex.parent.as<ImTextureID>(),
		size.x > 0 ? size : ImVec2(tex.w, tex.h),
		ImVec2(tex.x * 1.0 / tex.parent.width, tex.y * 1.0 / tex.parent.height),
		ImVec2((tex.x + tex.w) * 1.0 / tex.parent.width, (tex.y + tex.h) * 1.0 / tex.parent.height),
		ImVec4(0, 0, 0, 0), // bgcolor
		tint);
	// ImGui::PopStyleColor();
	// ImGui::PopStyleColor();

	if (!enabled) {
		ImGui::PopItemFlag();
		ImGui::PopStyleVar();
	}

	return ret;
}

bool BeginWindow(const char* title, bool* is_open, ImGuiWindowFlags flags) {
	if (!*is_open) {
		return false;
	}
	return ImGui::Begin(title, is_open, flags | ImGuiWindowFlags_NoCollapse);
}

void EndWindow() {
	return ImGui::End();
}

ImVec2 GameWindowPos() {
	return ImGui::GetMainViewport()->Pos;
}

void KeepInGameWindow() {
	ImGui::SetNextWindowViewport(ImGui::GetMainViewport()->ID);
}

void ForgetOutsidePlaces() {
	ImGuiContext& g = *ImGui::GetCurrentContext();
	short next = 120;
	for (ImGuiWindowSettings* s = g.SettingsWindows.begin(); s != nullptr; s = g.SettingsWindows.next_chunk(s)) {
		if (s->ViewportId == 0)
			continue; // (in the game window: its place is kept)
		s->ViewportId = 0;
		s->ViewportPos = ImVec2ih(0, 0);
		s->Pos = ImVec2ih(120, next);
		next = (short)std::min(next + 40, 400);
	}
}

} // namespace ImGuiUtils