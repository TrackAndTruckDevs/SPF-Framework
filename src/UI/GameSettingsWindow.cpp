#include "SPF/UI/GameSettingsWindow.hpp"

#include "SPF/Data/GameData/GameSettingsService.hpp"
#include "SPF/Localization/LocalizationManager.hpp"
#include "SPF/Logging/LoggerFactory.hpp"
#include "SPF/SPF_API/SPF_Icons.h"
#include "SPF/UI/BaseWindow.hpp"

#include "fmt/base.h"
#include "fmt/format.h"
#include "imgui.h"

#include <cctype>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace SPF::UI {
using namespace Localization;

namespace {

bool ContainsCaseInsensitive(const std::string& haystack, const char* needle) {
  if (needle == nullptr || needle[0] == '\0') return true;
  auto lower = [](unsigned char c) { return static_cast<char>(std::tolower(c)); };
  std::string h;
  h.reserve(haystack.size());
  for (char c : haystack) h.push_back(lower(c));
  std::string n;
  n.reserve(std::strlen(needle));
  for (const char* p = needle; *p; ++p) n.push_back(lower(static_cast<unsigned char>(*p)));
  return h.find(n) != std::string::npos;
}

// Marker colors next to each setting name:
//   white  — current value differs from the game default
//   blue   — transiently overridden (Apply)
//   orange — written to config.cfg this session (Save)
//   green  — pinned in framework_settings.json (Override, plugin-proof)
//   red    — changed by several plugins
constexpr ImVec4 kMarkerDiffers(1.0f, 1.0f, 1.0f, 1.0f);
constexpr ImVec4 kMarkerTransient(0.35f, 0.65f, 1.0f, 1.0f);
constexpr ImVec4 kMarkerSaved(1.0f, 0.65f, 0.0f, 1.0f);
constexpr ImVec4 kMarkerConflict(1.0f, 0.30f, 0.30f, 1.0f);
constexpr ImVec4 kMarkerLocked(0.30f, 0.90f, 0.40f, 1.0f);

}  // namespace

GameSettingsWindow::GameSettingsWindow(const std::string& componentName, const std::string& windowId, Data::GameData::GameSettingsService& gameSettingsService)
    : BaseWindow(componentName, windowId), m_gameSettingsService(gameSettingsService) {
  m_titleLocalizationKey = "gamesettings_window.title";
  RefreshLocalization();
}

void GameSettingsWindow::RefreshLocalization() {
  BaseWindow::RefreshLocalization();
  auto& loc = LocalizationManager::GetInstance();
  m_locNotReady = loc.Get("gamesettings_window.not_ready");
  m_locSearchHint = loc.Get("gamesettings_window.search_hint");
  m_locRefresh = loc.Get("gamesettings_window.refresh");
  m_locFilter = loc.Get("gamesettings_window.filter");
  m_locFilterAll = loc.Get("gamesettings_window.filter_all");
  m_locFilterChanged = loc.Get("gamesettings_window.filter_changed");
  m_locFilterLocked = loc.Get("gamesettings_window.filter_locked");
  m_locFilterDiffers = loc.Get("gamesettings_window.filter_differs");
  m_locFilterSaved = loc.Get("gamesettings_window.filter_saved");
  m_locColName = loc.Get("gamesettings_window.col_name");
  m_locColValue = loc.Get("gamesettings_window.col_value");
  m_locColDefault = loc.Get("gamesettings_window.col_default");
  m_locColState = loc.Get("gamesettings_window.col_state");
  m_locColActions = loc.Get("gamesettings_window.col_actions");
  m_locTipSet = loc.Get("gamesettings_window.tip_set");
  m_locTipSave = loc.Get("gamesettings_window.tip_save");
  m_locTipReplace = loc.Get("gamesettings_window.tip_replace");
  m_locTipUnpin = loc.Get("gamesettings_window.tip_unpin");
  m_locTipDefault = loc.Get("gamesettings_window.tip_default");
  m_locTipRestore = loc.Get("gamesettings_window.tip_restore");
  m_locChangedBy = loc.Get("gamesettings_window.changed_by");
  m_locConflict = loc.Get("gamesettings_window.conflict");
  m_locStateChangedBy = loc.Get("gamesettings_window.state_changed_by");
  m_locStateChangedYou = loc.Get("gamesettings_window.state_changed_you");
  m_locStateOverwrittenBy = loc.Get("gamesettings_window.state_overwritten_by");
  m_locStateOverwrittenYou = loc.Get("gamesettings_window.state_overwritten_you");
}

void GameSettingsWindow::EnsureRefresh() {
  auto& svc = m_gameSettingsService;
  m_isReady = svc.IsReady();
  if (!m_isReady) {
    m_items.clear();
    m_rowBufs.clear();
    m_snapshotValues.clear();
    m_overrides.clear();
    return;
  }

  RefreshOverrideSet();

  m_items.clear();
  const auto names = svc.List();
  m_items.reserve(names.size());
  for (const auto& name : names) {
    Item item;
    item.name = name;
    item.value = svc.Get(item.name).value_or("");
    item.defaultValue = svc.GetDefault(item.name).value_or("");
    item.readOnly = svc.IsReadOnly(item.name);

    switch (m_filter) {
      case RowFilter::Changed:
        if (m_overrides.count(item.name) == 0) continue;
        break;
      case RowFilter::Locked:
        if (!svc.IsFrameworkLocked(item.name.c_str())) continue;
        break;
      case RowFilter::Differs:
        if (item.value == item.defaultValue) continue;
        break;
      case RowFilter::Saved:
        if (!svc.SavedBy(item.name)) continue;
        break;
      case RowFilter::All:
        break;
    }
    m_items.push_back(std::move(item));
  }
  m_rowBufs.resize(m_items.size());
  m_snapshotValues.resize(m_items.size());
  for (size_t i = 0; i < m_items.size(); ++i) {
    std::snprintf(m_rowBufs[i].data(), kEditBufSize, "%s", m_items[i].value.c_str());
    m_snapshotValues[i] = m_items[i].value;
  }
}

void GameSettingsWindow::RefreshOverrideSet() {
  m_overrides.clear();
  for (auto& name : m_gameSettingsService.GetOverrideNames()) {
    m_overrides.insert(std::move(name));
  }
}

void GameSettingsWindow::PushLog(const std::string& line) {
  auto logger = Logging::LoggerFactory::GetInstance().GetLogger("GameSettingsUI");
  if (logger) logger->Debug("{}", line);
  m_logLines.push_back(line);
  if (m_logLines.size() > kMaxLogLines) {
    m_logLines.erase(m_logLines.begin());
  }
}

void GameSettingsWindow::DoSetAll() {
  auto& svc = m_gameSettingsService;
  size_t applied = 0;
  size_t failed = 0;
  for (size_t i = 0; i < m_items.size(); ++i) {
    if (m_items[i].readOnly) continue;
    if (m_items[i].value == m_rowBufs[i].data()) continue;
    if (svc.Set(m_items[i].name.c_str(), m_rowBufs[i].data())) {
      m_items[i].value = m_rowBufs[i].data();
      ++applied;
    } else {
      ++failed;
    }
  }
  PushLog("Set all: " + std::to_string(applied) + " applied, " + std::to_string(failed) + " failed");
  RefreshOverrideSet();
  if (m_filter != RowFilter::All) m_needsRefresh = true;
}

void GameSettingsWindow::DoSaveAll() {
  auto& svc = m_gameSettingsService;
  // Apply pending edits transiently first, then commit everything currently overridden.
  size_t applied = 0;
  for (size_t i = 0; i < m_items.size(); ++i) {
    if (m_items[i].readOnly) continue;
    if (m_items[i].value == m_rowBufs[i].data()) continue;
    if (svc.Set(m_items[i].name.c_str(), m_rowBufs[i].data())) {
      m_items[i].value = m_rowBufs[i].data();
      ++applied;
    }
  }

  const int saved = svc.SaveAll();
  if (saved == 0) {
    PushLog(applied > 0 ? "Save all: applied " + std::to_string(applied) + " but nothing to save" : "Save all: nothing to save (no changes)");
    RefreshOverrideSet();
    if (m_filter != RowFilter::All) m_needsRefresh = true;
    return;
  }

  PushLog("Save all: " + std::to_string(saved) + " value(s) written to the game's configuration (" + std::to_string(applied) + " pending applied)");
  RefreshOverrideSet();
  if (m_filter != RowFilter::All) m_needsRefresh = true;
}

void GameSettingsWindow::DoRevertAll() {
  auto& svc = m_gameSettingsService;
  PushLog("Revert all: restored " + std::to_string(svc.RestoreAll()) + " transient override(s)");
  m_needsRefresh = true;
}

void GameSettingsWindow::RenderContent() {
  auto& svc = m_gameSettingsService;

  if (ImGui::IsWindowAppearing()) m_needsRefresh = true;
  if (m_needsRefresh) {
    EnsureRefresh();
    m_needsRefresh = false;
  }

  // --- Toolbar ---
  ImGui::SetNextItemWidth(240.0f);
  ImGui::InputTextWithHint("##gs_search", m_locSearchHint.c_str(), m_searchBuf, sizeof(m_searchBuf));
  ImGui::SameLine();
  const char* filterItems[] = {
      m_locFilterAll.c_str(), m_locFilterChanged.c_str(), m_locFilterLocked.c_str(), m_locFilterDiffers.c_str(), m_locFilterSaved.c_str()};
  ImGui::SetNextItemWidth(160.0f);
  int filterIdx = static_cast<int>(m_filter);
  if (ImGui::Combo("##gs_filter", &filterIdx, filterItems, IM_ARRAYSIZE(filterItems))) {
    m_filter = static_cast<RowFilter>(filterIdx);
    m_needsRefresh = true;
  }
  ImGui::SameLine();
  ImGui::TextDisabled("%s", m_locFilter.c_str());
  ImGui::SameLine();
  if (ImGui::Button(m_locRefresh.c_str())) m_needsRefresh = true;
  ImGui::SameLine();
  ImGui::TextDisabled("(%zu)", m_items.size());

  if (!m_isReady) {
    ImGui::Spacing();
    ImGui::TextWrapped("%s", m_locNotReady.c_str());
    return;
  }

  // --- Action bar (icons with tooltips) ---
  if (ImGui::SmallButton(ICON_FA_CHECK "##gs_setall")) DoSetAll();
  ImGui::SetItemTooltip("%s", m_locTipSet.c_str());
  ImGui::SameLine();
  if (ImGui::SmallButton(ICON_FA_FLOPPY_DISK "##gs_saveall")) DoSaveAll();
  ImGui::SetItemTooltip("%s", m_locTipSave.c_str());
  ImGui::SameLine();
  if (ImGui::SmallButton(ICON_FA_CLOCK_ROTATE_LEFT "##gs_revertall")) DoRevertAll();
  ImGui::SetItemTooltip("%s", m_locTipRestore.c_str());

  ImGui::Spacing();

  // --- Rows table ---
  const float logHeight = m_logLines.empty() ? 0.0f : 140.0f;
  if (ImGui::BeginTable("##gs_rows", 5,
                        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp,
                        ImVec2(0.0f, -logHeight))) {
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn(m_locColName.c_str(), ImGuiTableColumnFlags_WidthStretch, 4.0f);
    ImGui::TableSetupColumn(m_locColValue.c_str(), ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn(m_locColDefault.c_str(), ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn(m_locColState.c_str(), ImGuiTableColumnFlags_WidthStretch, 4.0f);
    ImGui::TableSetupColumn(m_locColActions.c_str(), ImGuiTableColumnFlags_WidthStretch, 1.5f);
    ImGui::TableHeadersRow();

    for (size_t i = 0; i < m_items.size(); ++i) {
      const auto& item = m_items[i];
      if (!ContainsCaseInsensitive(item.name, m_searchBuf)) continue;

      const bool pending = item.value != m_rowBufs[i].data();
      const bool overridden = m_overrides.find(item.name) != m_overrides.end();
      const bool locked = svc.IsFrameworkLocked(item.name.c_str());
      const auto savedBy = svc.SavedBy(item.name);
      if (m_filter == RowFilter::Changed && !pending && !overridden) continue;

      ImGui::TableNextRow();

      // Name cell: color markers + name
      ImGui::TableNextColumn();
      bool haveDot = false;
      auto dot = [&haveDot](const ImVec4& color) {
        if (haveDot) ImGui::SameLine(0.0f, 2.0f);
        ImGui::TextColored(color, "\xE2\x97\x8F");  // ●
        haveDot = true;
      };
      if (item.value != item.defaultValue) dot(kMarkerDiffers);
      if (overridden) {
        std::string plugins;
        int pluginCount = 0;
        for (const std::string& owner : svc.GetOverrideOwners(item.name)) {
          if (owner == Data::GameData::GameSettingsService::kPlayer) continue;
          plugins += (pluginCount++ > 0 ? ", " : "") + owner;
        }
        dot(pluginCount > 1 ? kMarkerConflict : kMarkerTransient);
        if (pluginCount > 1) {
          ImGui::SetItemTooltip("%s\n%s", plugins.c_str(), m_locConflict.c_str());
        } else if (pluginCount == 1) {
          ImGui::SetItemTooltip("%s %s", m_locChangedBy.c_str(), plugins.c_str());
        }
      }
      if (savedBy) {
        dot(kMarkerSaved);
        if (!savedBy->empty()) ImGui::SetItemTooltip("%s %s", m_locChangedBy.c_str(), savedBy->c_str());
      }
      if (locked) dot(kMarkerLocked);
      if (haveDot) ImGui::SameLine(0.0f, 6.0f);
      ImGui::TextUnformatted(item.name.c_str());

      ImGui::TableNextColumn();
      if (item.readOnly) {
        ImGui::TextDisabled("%s", item.value.c_str());
      } else {
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputText(("##v_" + item.name).c_str(), m_rowBufs[i].data(), kEditBufSize);
      }

      ImGui::TableNextColumn();
      ImGui::TextDisabled("%s", item.defaultValue.c_str());

      ImGui::TableNextColumn();
      if (item.readOnly) {
        ImGui::TextDisabled("RO");
      } else if (overridden) {
        // Who changed the value, and what the player's value was before it.
        const std::vector<std::string> owners = svc.GetOverrideOwners(item.name);
        const std::string owner = owners.empty() ? std::string() : owners.back();
        const std::string previous = svc.OriginalValueOf(item.name).value_or(item.defaultValue);
        const std::string text = owner.empty()
                                     ? fmt::format(fmt::runtime(m_locStateChangedYou), item.value, previous)
                                     : fmt::format(fmt::runtime(m_locStateChangedBy), owner, item.value, previous);
        ImGui::TextColored(kMarkerTransient, "%s", text.c_str());
      } else if (savedBy) {
        // Written to the config this session: who did it and what was there before.
        const std::string previous = svc.SavedPrevious(item.name).value_or(item.defaultValue);
        const std::string text = savedBy->empty()
                                     ? fmt::format(fmt::runtime(m_locStateOverwrittenYou), previous)
                                     : fmt::format(fmt::runtime(m_locStateOverwrittenBy), *savedBy, previous);
        ImGui::TextColored(kMarkerSaved, "%s", text.c_str());
      } else if (pending) {
        ImGui::TextColored(ImVec4(1.0f, 0.9f, 0.3f, 1.0f), "EDIT");
      }

      // Action cell: icon buttons with tooltips; a locked row offers only
      // Replace (the way to change the pin itself).
      ImGui::TableNextColumn();
      if (!item.readOnly) {
        if (!locked) {
          if (ImGui::SmallButton((ICON_FA_CHECK "##s_" + item.name).c_str())) {
            if (svc.Set(item.name.c_str(), m_rowBufs[i].data())) {
              m_items[i].value = m_rowBufs[i].data();
              PushLog("APPLY " + item.name + " = \"" + m_rowBufs[i].data() + "\" (session)");
            } else {
              PushLog("APPLY FAILED: " + item.name + " = \"" + m_rowBufs[i].data() + "\"");
            }
            RefreshOverrideSet();
            if (m_filter != RowFilter::All) m_needsRefresh = true;
          }
          ImGui::SetItemTooltip("%s", m_locTipSet.c_str());
          ImGui::SameLine();
          if (ImGui::SmallButton((ICON_FA_FLOPPY_DISK "##p_" + item.name).c_str())) {
            if (svc.Set(item.name.c_str(), m_rowBufs[i].data(), true)) {
              m_items[i].value = m_rowBufs[i].data();
              m_snapshotValues[i] = m_items[i].value;
              PushLog("SAVE " + item.name + " = \"" + m_rowBufs[i].data() + (svc.IsProfileSetting(item.name) ? "\" (with the game's next profile save)" : "\" (config.cfg)"));
            } else {
              PushLog("SAVE FAILED: " + item.name + " = \"" + m_rowBufs[i].data() + "\"");
            }
            RefreshOverrideSet();
            if (m_filter != RowFilter::All) m_needsRefresh = true;
          }
          ImGui::SetItemTooltip("%s", m_locTipSave.c_str());
          ImGui::SameLine();
        }
        if (ImGui::SmallButton((ICON_FA_RIGHT_LEFT "##r_" + item.name).c_str())) {
          if (svc.SetFrameworkOverride(item.name.c_str(), m_rowBufs[i].data())) {
            m_items[i].value = m_rowBufs[i].data();
            PushLog("REPLACE " + item.name + " = \"" + m_rowBufs[i].data() + "\" (framework_settings.json)");
            m_needsRefresh = true;
          } else {
            PushLog("REPLACE FAILED: " + item.name + " = \"" + m_rowBufs[i].data() + "\"");
          }
        }
        ImGui::SetItemTooltip("%s", m_locTipReplace.c_str());
        if (locked) {
          ImGui::SameLine();
          if (ImGui::SmallButton((ICON_FA_XMARK "##x_" + item.name).c_str())) {
            if (svc.ClearFrameworkOverride(item.name.c_str())) {
              PushLog("UNPIN " + item.name + " removed from framework_settings.json");
              m_needsRefresh = true;
            } else {
              PushLog("UNPIN FAILED: " + item.name);
            }
          }
          ImGui::SetItemTooltip("%s", m_locTipUnpin.c_str());
        }
        if (!locked) {
          ImGui::SameLine();
          if (ImGui::SmallButton((ICON_FA_ARROW_ROTATE_LEFT "##d_" + item.name).c_str())) {
            if (svc.Set(item.name, item.defaultValue)) {
              PushLog("DEFAULT " + item.name + " restored");
              m_needsRefresh = true;
            } else {
              PushLog("DEFAULT FAILED: " + item.name);
            }
          }
          ImGui::SetItemTooltip("%s", m_locTipDefault.c_str());
          if (overridden) {
            ImGui::SameLine();
            if (ImGui::SmallButton((ICON_FA_CLOCK_ROTATE_LEFT "##u_" + item.name).c_str())) {
              if (svc.Restore(item.name.c_str())) {
                PushLog("RESTORE " + item.name + " -> player value");
                m_needsRefresh = true;
              } else {
                PushLog("RESTORE FAILED: " + item.name);
              }
            }
            ImGui::SetItemTooltip("%s", m_locTipRestore.c_str());
          }
        }
      }
    }
    ImGui::EndTable();
  }

  // --- Action log ---
  if (!m_logLines.empty()) {
    ImGui::BeginChild("##gs_log", ImVec2(0.0f, 130.0f), true);
    for (const auto& line : m_logLines) {
      ImGui::TextUnformatted(line.c_str());
    }
    ImGui::EndChild();
  }
}

}  // namespace SPF::UI
