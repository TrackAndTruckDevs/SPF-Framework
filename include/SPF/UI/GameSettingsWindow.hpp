/**
 * @file GameSettingsWindow.hpp
 * @brief UI window listing all game settings (cvars) with Get/Set/Save/Override.
 */

#pragma once

#include "SPF/Data/GameData/GameSettingsService.hpp"
#include "SPF/UI/BaseWindow.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <unordered_set>
#include <vector>

namespace SPF::UI {

/**
 * @class GameSettingsWindow
 * @brief UI over GameSettingsService: list all cvars, transient Apply,
 *        permanent Save to config.cfg, framework Override (plugin-proof pin)
 *        and rollbacks (session-start restore / game default).
 */
class GameSettingsWindow : public BaseWindow {
 public:
  GameSettingsWindow(const std::string& componentName, const std::string& windowId, Data::GameData::GameSettingsService& gameSettingsService);
  virtual ~GameSettingsWindow() = default;

 protected:
  void RenderContent() override;
  void RefreshLocalization() override;

 private:
  // Row filter over the marker states.
  enum class RowFilter { All, Changed, Locked, Differs, Saved };

  void EnsureRefresh();
  void RefreshOverrideSet();
  void DoSetAll();
  void DoSaveAll();
  void DoRevertAll();
  void PushLog(const std::string& line);

  static constexpr size_t kEditBufSize = 128;
  static constexpr size_t kMaxLogLines = 64;

  Data::GameData::GameSettingsService& m_gameSettingsService;

  // Rows (parallel arrays, index-aligned)
  struct Item {
    std::string name;
    std::string value;
    std::string defaultValue;
    bool readOnly = false;
  };
  std::vector<Item> m_items;
  std::vector<std::array<char, kEditBufSize>> m_rowBufs;
  std::vector<std::string> m_snapshotValues;    // value at last refresh (player state)
  std::unordered_set<std::string> m_overrides;  // names with active transient override

  bool m_isReady = false;
  bool m_needsRefresh = true;
  RowFilter m_filter = RowFilter::All;
  char m_searchBuf[128] = {};

  std::vector<std::string> m_logLines;

  // Localization keys
  std::string m_locNotReady;
  std::string m_locSearchHint;
  std::string m_locRefresh;
  std::string m_locFilter;
  std::string m_locFilterAll;
  std::string m_locFilterChanged;
  std::string m_locFilterLocked;
  std::string m_locFilterDiffers;
  std::string m_locFilterSaved;
  std::string m_locColName;
  std::string m_locColValue;
  std::string m_locColDefault;
  std::string m_locColState;
  std::string m_locColActions;
  // Full-sentence tooltips for the icon buttons (action semantics).
  std::string m_locTipSet;
  std::string m_locTipSave;
  std::string m_locTipReplace;
  std::string m_locTipUnpin;
  std::string m_locTipDefault;
  std::string m_locTipRestore;
  std::string m_locChangedBy;
  std::string m_locConflict;
  // State-column phrases: who changed the value and what it was before.
  std::string m_locStateChangedBy;
  std::string m_locStateChangedYou;
  std::string m_locStateOverwrittenBy;
  std::string m_locStateOverwrittenYou;
};

}  // namespace SPF::UI
