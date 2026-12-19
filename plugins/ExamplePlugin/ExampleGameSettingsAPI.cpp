/**
 * @file ExampleGameSettingsAPI.cpp
 * @brief Implementation of the SPF Game Settings API example.
 *
 * WHY a one-second refresh for the browser: listing a category walks every game
 * setting. Reading a single setting by name is cheap and can be done per frame.
 */
#include "ExampleGameSettingsAPI.hpp"

#include "SPF/SPF_API/SPF_GameSettings_API.h"
#include "SPF/SPF_API/SPF_UI_API.h"

#include "ExamplePlugin.hpp"

#include <string>
#include <vector>

namespace ExamplePlugin {

namespace {

// Same order as SPF_GSet_Category.
const char* const kCategoryNames[] = {"Not classified", "Graphics", "Audio", "Gameplay", "Interface", "Keys & Buttons", "Controls", "Online", "Accessibility"};
constexpr int kCategoryCount = static_cast<int>(sizeof(kCategoryNames) / sizeof(kCategoryNames[0]));

struct Row {
  std::string name;
  std::string value;
};

char s_name[64] = "g_mirrors";
int s_category = SPF_GSET_CATEGORY_INTERFACE;
int s_listedCategory = -1;
double s_listedAt = 0.0;
std::vector<Row> s_rows;

std::string ReadText(const SPF_GameSettings_API* settings, const char* name) {
  char buffer[1024];  // Longer values are cut, which is fine for display.
  if (settings->GSet_GetString(name, buffer, sizeof(buffer)) < 0) return "(absent)";
  return buffer;
}

/** One possible use: this plugin needs the mirrors, so tell the player when they are off. */
void RenderRequirement(SPF_UI_API* ui, const SPF_GameSettings_API* settings) {
  int mirrors = 0;
  if (!settings->GSet_GetInt("g_mirrors", &mirrors)) {
    ui->UI_TextDisabled("g_mirrors cannot be read: no conclusion, no warning.");
  } else if (mirrors == 0) {
    ui->UI_TextColored(1.0f, 0.6f, 0.2f, 1.0f, "This example needs the mirrors: show them with F2 (Show/Hide Side Mirrors On-Screen).");
  } else {
    ui->UI_TextColored(0.4f, 0.9f, 0.4f, 1.0f, "Mirrors are enabled.");
  }
}

void RenderLookup(SPF_UI_API* ui, const SPF_GameSettings_API* settings) {
  ui->UI_InputText("Setting name", s_name, sizeof(s_name), SPF_INPUT_TEXT_FLAG_NONE);
  if (!settings->GSet_Exists(s_name)) {
    ui->UI_TextDisabled("No such setting.");
    return;
  }
  ui->UI_Text(("Value: " + ReadText(settings, s_name)).c_str());
  ui->UI_Text(settings->GSet_IsLive(s_name) ? "Source: game memory (live)" : "Source: controls.sii (last save)");
  ui->UI_Text((std::string("Category: ") + kCategoryNames[settings->GSet_GetCategory(s_name)]).c_str());
}

/**
 * Session change: the player's value comes back with Restore, on unload, or on exit.
 *
 * WHY g_mph: the game switches the speed between km/h and mph at once. Not every setting has
 * a visible effect: changing g_mirrors alone does not show the mirrors.
 */
void RenderChange(SPF_UI_API* ui, const SPF_GameSettings_API* settings) {
  ui->UI_Text(("g_mph: " + ReadText(settings, "g_mph")).c_str());
  if (!settings->GSet_CanSet(PLUGIN_NAME, "g_mph")) {
    ui->UI_TextDisabled("Not available: unsupported game version, or the player decided this value.");
    return;
  }
  if (ui->UI_Button("Use mph", 0, 0)) settings->GSet_SetInt(PLUGIN_NAME, "g_mph", 1, SPF_GSET_SCOPE_SESSION);
  ui->UI_SameLine(0, -1);
  if (ui->UI_Button("Use km/h", 0, 0)) settings->GSet_SetInt(PLUGIN_NAME, "g_mph", 0, SPF_GSET_SCOPE_SESSION);
  ui->UI_SameLine(0, -1);
  if (ui->UI_Button("Restore the player's value", 0, 0)) settings->GSet_Restore(PLUGIN_NAME, "g_mph");
}

/**
 * Permanent change: writes the value into the game's config.cfg (SPF_GSET_SCOPE_CONFIG),
 * so the next session loads it. Used to verify the Game Settings window tooltips.
 */
float s_musicVolume = 0.0f;
bool s_musicVolumeLoaded = false;
const char* s_musicVolumeStatus = "";

void RenderWriteConfig(SPF_UI_API* ui, const SPF_GameSettings_API* settings) {
  if (!s_musicVolumeLoaded) {
    s_musicVolumeLoaded = settings->GSet_GetFloat("s_ui_music_volume", &s_musicVolume);
    if (!s_musicVolumeLoaded) {
      ui->UI_TextDisabled("s_ui_music_volume cannot be read.");
      return;
    }
  }

  ui->UI_Text(("Current value: " + ReadText(settings, "s_ui_music_volume")).c_str());
  ui->UI_InputFloat("New value", &s_musicVolume, 0.01f, 0.1f, "%.3f", SPF_INPUT_TEXT_FLAG_NONE);

  if (!settings->GSet_CanSet(PLUGIN_NAME, "s_ui_music_volume")) {
    ui->UI_TextDisabled("Not available: unsupported game version, or the player decided this value.");
    return;
  }
  if (ui->UI_Button("Write to config.cfg", 0, 0)) {
    const bool ok = settings->GSet_SetFloat(PLUGIN_NAME, "s_ui_music_volume", s_musicVolume, SPF_GSET_SCOPE_CONFIG);
    s_musicVolumeStatus = ok ? "Written to config.cfg." : "Refused: see GSet_CanSet.";
  }
  if (s_musicVolumeStatus[0] != '\0') ui->UI_Text(s_musicVolumeStatus);
}

void RefreshRows(const SPF_GameSettings_API* settings, double now) {
  if (s_listedCategory == s_category && now - s_listedAt < 1.0) return;
  s_listedCategory = s_category;
  s_listedAt = now;
  s_rows.clear();

  const auto category = static_cast<SPF_GSet_Category>(s_category);
  const int count = settings->GSet_GetCount(category);
  for (int i = 0; i < count; ++i) {
    char name[128];
    if (settings->GSet_GetNameAt(category, i, name, sizeof(name))) s_rows.push_back({name, ReadText(settings, name)});
  }
}

void RenderBrowser(SPF_UI_API* ui, const SPF_GameSettings_API* settings) {
  ui->UI_Combo("Category", &s_category, kCategoryNames, kCategoryCount);
  RefreshRows(settings, ui->UI_GetTime());

  ui->UI_Text((std::to_string(s_rows.size()) + " settings").c_str());
  if (ui->UI_BeginTable("game_settings", 2, static_cast<SPF_TableFlags>(SPF_TABLE_FLAG_ROW_BG | SPF_TABLE_FLAG_BORDERS | SPF_TABLE_FLAG_RESIZABLE), 0, 0, 0)) {
    for (const Row& row : s_rows) {
      ui->UI_TableNextRow(SPF_TABLE_ROW_FLAG_NONE, 0);
      ui->UI_TableNextColumn();
      ui->UI_Text(row.name.c_str());
      ui->UI_TableNextColumn();
      ui->UI_Text(row.value.c_str());
    }
    ui->UI_EndTable();
  }
}

}  // namespace

void RenderGameSettingsTab(SPF_UI_API* ui, void* user_data) {
  (void)user_data;

  const SPF_GameSettings_API* settings = g_ctx.gameSettingsAPI;
  if (!settings) {
    ui->UI_Text("Game Settings API is not available.");
    return;
  }
  if (!settings->GSet_IsReady()) ui->UI_Text("This game version is not supported: only keys and control settings can be read.");

  ui->UI_SeparatorText("Required option");
  RenderRequirement(ui, settings);
  ui->UI_SeparatorText("Change a setting for this session");
  RenderChange(ui, settings);
  ui->UI_SeparatorText("Write a setting to config.cfg");
  RenderWriteConfig(ui, settings);
  ui->UI_SeparatorText("Look up a setting");
  RenderLookup(ui, settings);
  ui->UI_SeparatorText("Browse");
  RenderBrowser(ui, settings);
}

}  // namespace ExamplePlugin
