#pragma once

#include "SPF/Config/IConfigService.hpp"
#include "SPF/Events/ConfigEvents.hpp"
#include "SPF/Events/EventManager.hpp"
#include "SPF/Events/UIEvents.hpp"
#include "SPF/Input/InputEvents.hpp"
#include "SPF/Modules/IBindableInput.hpp"
#include "SPF/UI/BaseWindow.hpp"
#include "SPF/Utils/Signal.hpp"

#include "nlohmann/json_fwd.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace SPF::UI {
class SettingsWindow : public BaseWindow {
 public:
  SettingsWindow(const std::string& componentName, const std::string& windowId, Config::IConfigService& configService, const std::vector<std::string>& logLevels, Events::EventManager& eventManager);

 protected:
  void RenderContent() override;
  void RefreshLocalization() override;

 private:
  void OnFocusComponent(const Events::UI::FocusComponentInSettingsWindow& e);
  void PopulateConfigurableComponents();
  void UpdateHardwareCodeUsageCount(const Events::Config::OnKeybindsModified& e);
  void RenderSettingsNode(const std::string& key, const nlohmann::ordered_json& node, const std::string& systemName, const std::string& currentPath, int depth);
  void RenderKeybindsSettings();
  void DrawSettingsRows(const nlohmann::ordered_json& settingsNode, const std::string& systemName, const std::string& parentPath);

  Config::IConfigService& m_configService;
  std::vector<std::string> m_logLevels;
  Events::EventManager& m_eventManager;

  std::unique_ptr<Utils::Sink<void(const Events::UI::FocusComponentInSettingsWindow&)>> m_onFocusComponentSink;
  std::unique_ptr<Utils::Sink<void(const Events::Config::OnKeybindsModified&)>> m_onKeybindsModifiedSink;

  // Note: both the "press a key" capture/conflict popup (UI::KeyCapturePopup) and the
  // "binding details" gear-icon popup (UI::BindingDetailsPopup) are now shared components
  // owned by UIManager, so they can also be triggered by plugins via SPF_KeyBinds_API's
  // Kbind_OpenRebindPopup / Kbind_OpenBindingDetailsPopup. See UIManager::GetKeyCapturePopup()
  // and UIManager::GetBindingDetailsPopup().
  std::map<uint32_t, int> m_hardwareCodeUsageCount;

  // Slider edits are deferred: the widget edits a pending value while the mouse is held,
  // and OnRequestSettingChange fires only on deactivation (mouse release), so settings
  // like UI scale are not re-applied on every drag frame.
  std::map<std::string, int> m_pendingIntSliderValues;
  std::map<std::string, float> m_pendingFloatSliderValues;

  std::vector<std::string> m_configurableComponents;
  std::string m_currentComponent = "framework";

  // Drawer state
  std::string m_keybindsDrawerTitleKey;
  std::string m_keybindsActionHeaderKey;
  std::string m_keybindsKeyHeaderKey;

  std::string m_keybindsUnassignedTextKey;
  std::string m_keybindsLockTooltipKey;

  std::string m_noConfigurableComponentsKey;
  std::string m_componentInfoErrorKey;
  std::string m_noConfigurableSystemsKey;
  std::string m_keybindsNotAvailableKey;
  std::string m_settingHeaderKey;
  std::string m_valueHeaderKey;
  std::string m_nullValueFormatKey;

  float m_keybindsDrawerHeight = 0.0f;
  float m_keybindsDrawerMinHeight = 35.0f;
  float m_keybindsDrawerMaxHeight = 0.0f;
  bool m_keybindsDrawerExpanded = false;
  bool m_keybindsDrawerDragging = false;
};
}  // namespace SPF::UI
