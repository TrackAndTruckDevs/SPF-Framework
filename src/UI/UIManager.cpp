#include "SPF/UI/UIManager.hpp"

#include "SPF/Config/IConfigService.hpp"
#include "SPF/Core/InitializationReport.hpp"
#include "SPF/Data/GameData/ClimateService.hpp"
#include "SPF/Data/GameData/EconomyService.hpp"
#include "SPF/Data/GameData/GameSettingsService.hpp"
#include "SPF/Data/GameData/GameWorldService.hpp"
#include "SPF/Data/GameData/SoundService.hpp"
#include "SPF/Events/EventManager.hpp"
#include "SPF/Events/PluginEvents.hpp"
#include "SPF/Events/SystemEvents.hpp"
#include "SPF/GameCamera/GameCameraDebugAnimation.hpp"
#include "SPF/GameCamera/GameCameraManager.hpp"  // For animation input blocking
#include "SPF/Hooks/DXGIHook.hpp"
#include "SPF/Input/InputEvents.hpp"
#include "SPF/Input/InputManager.hpp"
#include "SPF/Localization/LocalizationManager.hpp"
#include "SPF/Logging/Logger.hpp"
#include "SPF/Logging/LoggerFactory.hpp"
#include "SPF/Modules/CommunicationManager.hpp"
#include "SPF/Modules/ITelemetryService.hpp"
#include "SPF/Modules/KeyBindsManager.hpp"
#include "SPF/Modules/PluginManager.hpp"
#include "SPF/Renderer/Renderer.hpp"
#include "SPF/SPF_API/SPF_Icons.h"
#include "SPF/SPF_API/SPF_UI_API.h"
#include "SPF/System/ApiService.hpp"
#include "SPF/System/EnvironmentManager.hpp"
#include "SPF/UI/BaseWindow.hpp"
#include "SPF/UI/BindingDetailsPopup.hpp"
#include "SPF/UI/CameraWindow.hpp"   // Added for CameraWindow creation
#include "SPF/UI/ClimateWindow.hpp"  // Added for ClimateWindow creation
#include "SPF/UI/EconomyWindow.hpp"  // Added for EconomyWindow creation
#include "SPF/UI/Fonts/FontAwesome7.h"
#include "SPF/UI/Fonts/FontAwesome7Brands.h"
#include "SPF/UI/Fonts/NotoSansBold.h"
#include "SPF/UI/Fonts/NotoSansBoldItalic.h"
#include "SPF/UI/Fonts/NotoSansItalic.h"
#include "SPF/UI/Fonts/NotoSansKRRegular.h"
#include "SPF/UI/Fonts/NotoSansMedium.h"
#include "SPF/UI/Fonts/NotoSansMediumItalic.h"
#include "SPF/UI/Fonts/NotoSansRegular.h"
#include "SPF/UI/Fonts/NotoSansSCRegular.h"
#include "SPF/UI/Fonts/RobotoMonoRegular.h"
#include "SPF/UI/GameSettingsWindow.hpp"  // Added for GameSettingsWindow creation
#include "SPF/UI/GameWorldWindow.hpp"     // Added for GameWorldWindow creation
#include "SPF/UI/HooksWindow.hpp"         // Added for HooksWindow creation
#include "SPF/UI/IMESupport.hpp"
#include "SPF/UI/InfoWindow.hpp"  // Added for InfoWindow creation
#include "SPF/UI/KeyCapturePopup.hpp"
#include "SPF/UI/LoggerWindow.hpp"        // Added for LoggerWindow creation
#include "SPF/UI/MainWindow.hpp"          // Added for MainWindow creation
#include "SPF/UI/MainWindow.hpp"          // Required for dynamic_cast and GetMainDockspaceID
#include "SPF/UI/NotificationWindow.hpp"  // Added for Notifications
#include "SPF/UI/PluginProxyWindow.hpp"
#include "SPF/UI/PluginsWindow.hpp"    // Added for PluginsWindow creation
#include "SPF/UI/SettingsWindow.hpp"   // Added for SettingsWindow creation
#include "SPF/UI/SettingsWindow.hpp"   // Required for dynamic_cast
#include "SPF/UI/SoundWindow.hpp"      // Added for SoundWindow creation
#include "SPF/UI/TelemetryWindow.hpp"  // Added for TelemetryWindow creation
#include "SPF/UI/ToolsWindow.hpp"      // Added for ToolsWindow creation
#include "SPF/UI/UISounds.hpp"
#include "SPF/UI/UIStyle.hpp"
#include "SPF/UI/WelcomeWindow.hpp"  // Added for WelcomeWindow creation
#include "SPF/Utils/Signal.hpp"
#include "SPF/Utils/Windows.hpp"

#include "imgui.h"
#include "imgui_internal.h"
#include "nlohmann/json_fwd.hpp"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <ios>
#include <libloaderapi.h>
#include <map>
#include <memory>
#include <minwindef.h>
#include <string>
#include <utility>
#include <vector>
#include <windef.h>
#include <wingdi.h>

namespace SPF::UI {
using namespace SPF::Logging;
using namespace SPF::Input;

// Static method to get the singleton instance
UIManager& UIManager::GetInstance() {
  static UIManager instance;
  return instance;
}

// Parameterless constructor for Singleton pattern
UIManager::UIManager()
    : m_eventManager(nullptr),  // Initialize all member pointers to nullptr
      m_inputManager(nullptr),
      m_configService(nullptr),
      m_keyBindsManager(nullptr),
      m_pluginManager(nullptr),
      m_communicationManager(nullptr),
      m_onPluginDidLoadSink(nullptr),         // will be initialized in Init()
      m_onPluginWillBeUnloadedSink(nullptr),  // will be initialized in Init()
      m_onReleaseNotesReceivedSink(nullptr),  // will be initialized in Init()
      m_onPluginUpdateAvailableSink(nullptr)  // will be initialized in Init()
{
  // No dependencies are passed here, they will be passed via Init()
}

void UIManager::Init(Events::EventManager& eventManager, Input::InputManager& inputManager, Config::IConfigService& configService, Modules::KeyBindsManager& keyBindsManager, Modules::PluginManager& pluginManager,
                     Modules::CommunicationManager& communicationManager, Logging::LoggerFactory& loggerFactory, Modules::ITelemetryService& telemetryService) {
  m_eventManager = &eventManager;
  m_inputManager = &inputManager;
  m_configService = &configService;
  m_keyBindsManager = &keyBindsManager;
  m_pluginManager = &pluginManager;
  m_communicationManager = &communicationManager;
  m_loggerFactory = &loggerFactory;
  m_telemetryService = &telemetryService;

  // Initialize and connect sinks
  m_onPluginDidLoadSink = std::make_unique<Utils::Sink<void(const Events::OnPluginDidLoad&)>>(m_eventManager->System.OnPluginDidLoad);
  m_onPluginWillBeUnloadedSink = std::make_unique<Utils::Sink<void(const Events::OnPluginWillBeUnloaded&)>>(m_eventManager->System.OnPluginWillBeUnloaded);
  m_onReleaseNotesReceivedSink = std::make_unique<Utils::Sink<void(const System::ChangelogData&)>>(m_communicationManager->OnReleaseNotesReceived);
  m_onPluginUpdateAvailableSink = std::make_unique<Utils::Sink<void(const Events::OnPluginUpdateAvailable&)>>(m_communicationManager->OnPluginUpdateAvailable);

  m_onPluginDidLoadSink->Connect<&UIManager::OnPluginLoaded>(this);
  m_onPluginWillBeUnloadedSink->Connect<&UIManager::OnPluginUnloaded>(this);
  m_onReleaseNotesReceivedSink->Connect<&UIManager::OnReleaseNotesReceived>(this);
  m_onPluginUpdateAvailableSink->Connect<&UIManager::NotifyPluginUpdateAvailable>(this);
}

void UIManager::CloseFocusedWindow() {
  ImGuiContext& g = *ImGui::GetCurrentContext();

  // Priority 1: Check for and close any open popups/modals
  if (g.OpenPopupStack.Size > 0) {
    g.OpenPopupStack.clear();  // Brute-force close. May have side effects.
    return;                    // Popups handled, do nothing else.
  }

  IWindow* focusedWindow = nullptr;
  ImGuiWindow* navWindow = g.NavWindow;

  if (navWindow) {
    const char* navWindowName = navWindow->Name;
    for (const auto& window : m_windows) {
      if (!window || !window->IsVisible()) {
        continue;
      }

      std::string expectedName = std::string(window->GetWindowTitle()) + "###" + window->GetComponentName() + "_" + window->GetWindowId();
      if (strcmp(navWindowName, expectedName.c_str()) == 0) {
        focusedWindow = window.get();
        break;
      }
    }
  }

  // If no specific window is focused, but the UI is active, close the main window.
  if (!focusedWindow) {
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_AnyWindow)) {
      if (auto* mainWindow = dynamic_cast<MainWindow*>(GetWindow("framework", "main_window"))) {
        if (mainWindow->IsVisible()) {
          mainWindow->SetVisibility(false);
        }
      }
    }
    return;
  }

  auto* baseWindow = dynamic_cast<BaseWindow*>(focusedWindow);
  if (!baseWindow) {
    return;  // Not a BaseWindow, do nothing.
  }

  // If it's the main window, close it.
  if (baseWindow->GetWindowId() == "main_window") {
    baseWindow->SetVisibility(false);
    return;
  }

  // If the window is configured to be dockable AND it's currently undocked, then re-dock it.
  if (baseWindow->IsConfiguredAsDockable() && !baseWindow->IsDocked()) {
    baseWindow->SetDocked(true);
  }
  // Otherwise (it's either a docked window or a floating plugin window)
  else {
    // If it's docked, close the main window.
    if (baseWindow->IsDocked()) {
      if (auto* mainWindow = dynamic_cast<MainWindow*>(GetWindow("framework", "main_window"))) {
        mainWindow->SetVisibility(false);
      }
    }
    // If it's a floating window not configured for docking, just hide it.
    else {
      baseWindow->SetVisibility(false);
    }
  }
}

UIManager::~UIManager() {
  // Ensure shutdown is called, even if not explicitly done.
  Shutdown();
}

Core::InitializationReport UIManager::Initialize(const std::map<std::string, nlohmann::ordered_json>* allUIConfigs) {
  m_allUIConfigs = allUIConfigs;  // Still needed for settings application

  auto logger = LoggerFactory::GetInstance().GetLogger("UIManager");
  logger->Info("Initializing UIManager...");
  InitializeImGui();

  // Constructed here rather than in Init(): Init() runs before
  // LocalizationManager::Initialize(), so a KeyCapturePopup built there would
  // permanently cache raw/untranslated strings (RefreshLocalization only
  // re-fires later on an actual language change, which may never happen in
  // a session). By this point localization data is already loaded.
  m_keyCapturePopup = std::make_unique<KeyCapturePopup>(*m_eventManager, *m_configService);
  m_bindingDetailsPopup = std::make_unique<BindingDetailsPopup>(*m_eventManager, *m_configService);

  // NOTE: The loop that created plugin windows has been removed.
  // That logic will be moved to the OnPluginLoaded event handler.

  Core::InitializationReport report;
  report.ServiceName = "UIManager";
  report.InfoMessages.push_back("ImGui context initialized successfully.");

  // Register framework-specific actions now that the KeyBindsManager is initialized.
  m_keyBindsManager->RegisterAction("framework.input.toggle_mouse_overridden", [this]() { ToggleMouseOverridden(); });
  m_keyBindsManager->RegisterAction("framework.ui.close_focused", [this]() { CloseFocusedWindow(); });

  return report;
}

void UIManager::Shutdown() {
  ShutdownImGui();
  m_windows.clear();
  m_fonts.clear();

  // Reset state variables
  m_allUIConfigs = nullptr;
  m_windowToFocus.clear();
  m_lastFocusedDockedWindowId.clear();
  m_wasShellVisibleLastFrame = false;
  m_isMouseControlOverridden = false;
  m_notificationWindow.reset();
  m_onPluginUpdateAvailableSink.reset();
}

void UIManager::RegisterWindow(std::shared_ptr<IWindow> window) {
  if (!window) return;

  // Apply settings before adding the window - read directly from ConfigService
  if (m_configService) {
    const auto& componentName = window->GetComponentName();
    const auto& windowId = window->GetWindowId();

    // Get the window settings from the "ui" system
    nlohmann::ordered_json windowConfig = m_configService->GetValue(componentName, "ui.windows." + windowId, nlohmann::ordered_json::object());

    if (windowConfig.is_object()) {
      nlohmann::ordered_json strippedConfig;

      for (const auto& [key, node] : windowConfig.items()) {
        if (node.is_object() && node.contains("_value")) {
          strippedConfig[key] = node["_value"];
        } else {
          // If it's a raw value (e.g. from a fresh manifest-based config), use it as is
          strippedConfig[key] = node;
        }
      }
      window->ApplySettings(strippedConfig);
    }
  }

  m_windows.push_back(std::move(window));
}

void UIManager::ApplyDeveloperMode(bool enabled) {
  auto logger = LoggerFactory::GetInstance().GetLogger("UIManager");
  if (logger) logger->Info("Applying {} mode...", (enabled ? "Developer" : "User"));

  for (auto& window : m_windows) {
    if (!window) continue;

    if (window->IsDeveloperOnly()) {
      auto* base = dynamic_cast<BaseWindow*>(window.get());
      if (base) {
        base->SetVisibility(enabled);
        // Persist to config so it's saved correctly
        m_configService->SetValue(window->GetComponentName(), "ui.windows." + window->GetWindowId() + ".is_visible", enabled);
      }
    }
  }
  m_configService->SaveAllDirty();
}

std::map<std::string, nlohmann::ordered_json> UIManager::GetAllWindowSettings() const {
  std::map<std::string, nlohmann::ordered_json> allSettings;
  for (const auto& window : m_windows) {
    if (!window || !window->IsPersistent()) continue;
    // This structure assumes settings are grouped by component
    allSettings[window->GetComponentName()]["windows"][window->GetWindowId()] = window->GetCurrentSettings();
  }
  return allSettings;
}

void UIManager::ShowNotification(const std::string& message, int type, SPF_Notification_DisplayMode mode) {
  if (m_notificationWindow) {
    float duration = m_configService->GetValue("framework", "settings.notification_duration", 3.0f).get<float>();
    bool playSound = m_configService->GetValue("framework", "settings.notification_sound", true).get<bool>();
    m_notificationWindow->Show(message, type, duration, mode, playSound);
  }
}

SPF_Notification_Handle UIManager::ShowNotificationEx(const SPF_Notification_Params* params) {
  if (m_notificationWindow && params) {
    SPF_Notification_Params p = *params;
    if (p.duration < 0.0f) {
      p.duration = m_configService->GetValue("framework", "settings.notification_duration", 3.0f).get<float>();
    }
    bool playSound = m_configService->GetValue("framework", "settings.notification_sound", true).get<bool>();
    return m_notificationWindow->ShowEx(p, playSound);
  }
  return nullptr;
}

void UIManager::HideNotification(SPF_Notification_Handle handle) {
  if (m_notificationWindow) {
    m_notificationWindow->Hide(handle);
  }
}

const Events::OnPluginUpdateAvailable* UIManager::GetPluginUpdate(const std::string& pluginId) const {
  auto it = m_pluginUpdates.find(pluginId);
  if (it != m_pluginUpdates.end()) {
    return &it->second;
  }
  return nullptr;
}

void UIManager::PlayTransition(int type, float duration, bool reverse, int color) {
  m_activeTransition.type = type;
  m_activeTransition.duration = (duration > 0.0f) ? duration : 0.001f;
  m_activeTransition.reverse = reverse;
  m_activeTransition.colorPreset = color;
  m_activeTransition.startTime = static_cast<float>(ImGui::GetTime());
  m_activeTransition.active = true;
}

void UIManager::ProcessTransitions() {
  if (!m_activeTransition.active) return;

  float currentTime = static_cast<float>(ImGui::GetTime());
  float elapsed = currentTime - m_activeTransition.startTime;
  float progress = elapsed / m_activeTransition.duration;

  if (progress >= 1.0f) {
    m_activeTransition.active = false;
    // Even if finished, we might want to stay at 100% for one frame
    // but usually fire-and-forget ends here.
    return;
  }

  ImDrawList* drawList = ImGui::GetForegroundDrawList();
  if (!drawList) return;

  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  ImVec2 p_min = viewport->Pos;
  ImVec2 p_max = {viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y};
  float w = viewport->Size.x;
  float h = viewport->Size.y;

  // Determine Base Color using style presets
  ImVec4 col = Colors::BLACK;
  switch (m_activeTransition.colorPreset) {
    case 1:
      col = Colors::WHITE;
      break;  // SPF_TRANS_COLOR_WHITE
    case 2:
      col = Colors::SEPIA;
      break;  // SPF_TRANS_COLOR_SEPIA
    case 3:
      col = Colors::GRAY;
      break;  // SPF_TRANS_COLOR_GRAY
  }

  float alpha = 1.0f;

  // Adjust progress if reversed
  float t = m_activeTransition.reverse ? (1.0f - progress) : progress;

  switch (m_activeTransition.type) {
    case 0:  // SPF_TRANS_FADE
      alpha = t;
      drawList->AddRectFilled(p_min, p_max, ImGui::ColorConvertFloat4ToU32({col.x, col.y, col.z, alpha}));
      break;

    case 1:  // SPF_TRANS_CROSS (0 -> 100 -> 0)
      alpha = (progress < 0.5f) ? (progress * 2.0f) : (1.0f - (progress - 0.5f) * 2.0f);
      drawList->AddRectFilled(p_min, p_max, ImGui::ColorConvertFloat4ToU32({col.x, col.y, col.z, alpha}));
      break;

    case 2:  // SPF_TRANS_FLASH (Fast in, slow out)
      if (progress < 0.2f)
        alpha = progress / 0.2f;
      else
        alpha = 1.0f - (progress - 0.2f) / 0.8f;
      drawList->AddRectFilled(p_min, p_max, ImGui::ColorConvertFloat4ToU32({col.x, col.y, col.z, alpha}));
      break;

    case 3:  // SPF_TRANS_LETTERBOX
    {
      float barHeight = (h * 0.12f) * t;
      drawList->AddRectFilled(p_min, {p_max.x, p_min.y + barHeight}, ImGui::ColorConvertFloat4ToU32(col));
      drawList->AddRectFilled({p_min.x, p_max.y - barHeight}, p_max, ImGui::ColorConvertFloat4ToU32(col));
      break;
    }

    case 4:  // SPF_TRANS_WIPE_LEFT (Right to Left)
      drawList->AddRectFilled({p_max.x - w * t, p_min.y}, p_max, ImGui::ColorConvertFloat4ToU32(col));
      break;

    case 5:  // SPF_TRANS_WIPE_RIGHT (Left to Right)
      drawList->AddRectFilled(p_min, {p_min.x + w * t, p_max.y}, ImGui::ColorConvertFloat4ToU32(col));
      break;

    case 6:  // SPF_TRANS_WIPE_TOP (Bottom to Top)
      drawList->AddRectFilled({p_min.x, p_max.y - h * t}, p_max, ImGui::ColorConvertFloat4ToU32(col));
      break;

    case 7:  // SPF_TRANS_WIPE_BOTTOM (Top to Bottom)
      drawList->AddRectFilled(p_min, {p_max.x, p_min.y + h * t}, ImGui::ColorConvertFloat4ToU32(col));
      break;

    case 8:  // SPF_TRANS_SHUTTER_H
    {
      float halfW = (w / 2.0f) * t;
      drawList->AddRectFilled(p_min, {p_min.x + halfW, p_max.y}, ImGui::ColorConvertFloat4ToU32(col));
      drawList->AddRectFilled({p_max.x - halfW, p_min.y}, p_max, ImGui::ColorConvertFloat4ToU32(col));
      break;
    }

    case 9:  // SPF_TRANS_SHUTTER_V
    {
      float halfH = (h / 2.0f) * t;
      drawList->AddRectFilled(p_min, {p_max.x, p_min.y + halfH}, ImGui::ColorConvertFloat4ToU32(col));
      drawList->AddRectFilled({p_min.x, p_max.y - halfH}, p_max, ImGui::ColorConvertFloat4ToU32(col));
      break;
    }

    case 10:  // SPF_TRANS_RADIAL
    {
      float maxRadius = sqrtf(w * w + h * h) / 2.0f;
      drawList->AddCircleFilled({p_min.x + w / 2.0f, p_min.y + h / 2.0f}, maxRadius * t, ImGui::ColorConvertFloat4ToU32(col), 64);
      break;
    }
  }
}

void UIManager::ToggleMouseOverridden() {
  auto* mainWindow = dynamic_cast<MainWindow*>(GetWindow("framework", "main_window"));
  const bool isShellVisible = mainWindow && mainWindow->IsVisible();

  bool isAnyWindowTrulyVisible = false;
  for (const auto& window : m_windows) {
    bool should_render = false;
    if (auto* baseWindow = dynamic_cast<BaseWindow*>(window.get())) {
      should_render = baseWindow->IsVisible() && (!baseWindow->IsDocked() || isShellVisible);
    } else {
      should_render = window->IsVisible();
    }

    if (should_render) {
      isAnyWindowTrulyVisible = true;
      break;
    }
  }

  if (!isAnyWindowTrulyVisible) {
    return;  // Do nothing if no UI is actually visible
  }

  m_isMouseControlOverridden = !m_isMouseControlOverridden;
  auto logger = LoggerFactory::GetInstance().GetLogger("UIManager");
  if (logger) logger->Debug("Mouse control override toggled by hotkey. New state: {}", m_isMouseControlOverridden);
}

ImFont* UIManager::GetFont(const std::string& name) const {
  auto it = m_fonts.find(name);
  if (it != m_fonts.end()) {
    return it->second;
  }
  return nullptr;
}

IWindow* UIManager::GetWindow(const std::string& componentName, const std::string& windowId) const {
  for (const auto& window : m_windows) {
    if (window->GetComponentName() == componentName && window->GetWindowId() == windowId) {
      return window.get();
    }
  }
  return nullptr;
}

// Helper function to process rendering for a single window
void RenderWindow(IWindow* window, ImGuiID mainDockspaceId, bool isShellVisible) {
  if (!window) return;

  auto* baseWindow = dynamic_cast<BaseWindow*>(window);

  bool should_render = false;
  bool is_docked = false;
  if (baseWindow) {
    is_docked = baseWindow->IsDocked();
    should_render = baseWindow->IsVisible() && (!is_docked || isShellVisible);
  } else {
    should_render = window->IsVisible();
  }

  if (should_render) {
    // If the window is docked, make its background transparent
    // so the main window's background shows through.
    if (is_docked) {
      ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    }

    if (baseWindow && baseWindow->IsConfiguredAsDockable() && is_docked) {
      ImGui::SetNextWindowDockID(mainDockspaceId, ImGuiCond_Always);
    }

    window->Render();

    // Pop the style color if it was pushed
    if (is_docked) {
      ImGui::PopStyleColor();
    }
  }
}

namespace {
/** @brief GetDpiForWindow (Windows 10+), loaded at runtime because the SDK target is older. 0 when unavailable. */
unsigned GetWindowDpi(HWND hwnd) {
  using Fn = UINT(WINAPI*)(HWND);
  static const Fn fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("user32.dll"), "GetDpiForWindow")));
  return fn ? fn(hwnd) : 0u;
}
}  // namespace

void UIManager::Update() {
  // Effective scale = resolution scale (1080p reference) x user setting. Re-applied whenever either one changes,
  // e.g. when the game switches resolution.
  const ImVec2 displaySize = ImGui::GetIO().DisplaySize;
  const bool displayKnown = displaySize.x > 0.0f && displaySize.y > 0.0f;  // Unknown (-1) before the first frame
  const float effectiveScale = Style::ComputeResolutionScale(displaySize.y) * m_uiScaleFactor;
  const bool resolutionChanged = displayKnown && (displaySize.x != m_lastLoggedDisplaySize.x || displaySize.y != m_lastLoggedDisplaySize.y);
  if (effectiveScale != m_lastAppliedScale || resolutionChanged) {
    auto logger = LoggerFactory::GetInstance().GetLogger("UIManager");
    if (logger) {
      if (displayKnown) {
        logger->Info("UI scale: {:.2f} (resolution {}x{}, user setting {:.2f})", effectiveScale, displaySize.x, displaySize.y, m_uiScaleFactor);
        // Diagnostics: the resolution above is the game window's client area as seen by this process. With Windows
        // display scaling and a DPI-unaware game, it can differ from the real backbuffer / monitor resolution.
        if (HWND hwnd = Hooks::DXGIHook::MainWindow) {
          RECT client{};
          GetClientRect(hwnd, &client);
          HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
          MONITORINFOEXA info{};
          info.cbSize = sizeof(info);
          DEVMODEA mode{};
          mode.dmSize = sizeof(mode);
          if (monitor && GetMonitorInfoA(monitor, &info) && EnumDisplaySettingsA(info.szDevice, ENUM_CURRENT_SETTINGS, &mode)) {
            logger->Info("Display diagnostics: client {}x{}, monitor rect {}x{}, monitor mode {}x{}, window DPI {}",
                         client.right - client.left,
                         client.bottom - client.top,
                         info.rcMonitor.right - info.rcMonitor.left,
                         info.rcMonitor.bottom - info.rcMonitor.top,
                         mode.dmPelsWidth,
                         mode.dmPelsHeight,
                         GetWindowDpi(hwnd));
          }
        }
      } else {
        logger->Info("UI scale: {:.2f} (resolution not known yet, user setting {:.2f})", effectiveScale, m_uiScaleFactor);
      }
    }
    if (displayKnown) m_lastLoggedDisplaySize = displaySize;
  }
  if (effectiveScale != m_lastAppliedScale) {
    m_lastAppliedScale = effectiveScale;
    Style::ApplyGameStyle(effectiveScale);
    // Window positions and sizes are stored at 1080p scale: re-apply them at the new scale.
    for (auto& window : m_windows) {
      if (auto base = std::dynamic_pointer_cast<BaseWindow>(window)) base->OnUIScaleChanged();
    }
  }

  // 1. Process unload queue at the beginning of the update phase
  m_pluginManager->ProcessUnloadQueue();

  // 2. Process pending font requests BEFORE any ImGui NewFrame calls
  if (m_fontAtlasRebuildPending) {
    auto logger = LoggerFactory::GetInstance().GetLogger("UIManager");
    logger->Info("New fonts requested. Rebuilding font atlas...");

    ImGuiIO& io = ImGui::GetIO();

    for (auto& req : m_pendingFontRequests) {
      ImFontConfig config;
      config.MergeMode = req.merge;
      config.PixelSnapH = true;

      ImFont* font = nullptr;
      if (req.isMemory) {
        // Transfer ownership of data to a long-lived buffer in UIManager
        auto persistedData = std::make_unique<std::vector<unsigned char>>(std::move(req.data));

        if (req.isCompressed) {
          font = io.Fonts->AddFontFromMemoryCompressedTTF(persistedData->data(), static_cast<int>(persistedData->size()), req.size_pixels, &config, req.ranges.empty() ? nullptr : req.ranges.data());
        } else {
          font = io.Fonts->AddFontFromMemoryTTF(persistedData->data(), static_cast<int>(persistedData->size()), req.size_pixels, &config, req.ranges.empty() ? nullptr : req.ranges.data());
        }

        m_fontDataBuffers.push_back(std::move(persistedData));
      } else {
        font = io.Fonts->AddFontFromFileTTF(req.path.c_str(), req.size_pixels, &config, req.ranges.empty() ? nullptr : req.ranges.data());
      }

      if (font) {
        m_fonts[req.name] = font;
        logger->Info("Font '{}' successfully added to atlas.", req.name);
      } else {
        logger->Error("Failed to load font '{}'.", req.name);
      }
    }

    m_pendingFontRequests.clear();

    if (io.Fonts->Build()) {
      if (m_renderer) {
        m_renderer->RefreshFontAtlas();
        logger->Info("Font atlas rebuilt and GPU texture updated.");
      }
    }
    m_fontAtlasRebuildPending = false;
  }

  ProcessPluginChangeNotices();
}

void UIManager::ProcessPluginChangeNotices() {
  auto notices = Data::GameData::GameSettingsService::GetInstance().DrainPluginChangeNotices();
  if (!notices.empty()) {
    if (m_pendingPluginNotices.empty()) m_pluginNoticePendingSince = std::chrono::steady_clock::now();
    m_lastPluginNoticeArrival = std::chrono::steady_clock::now();
    m_pendingPluginNotices.insert(m_pendingPluginNotices.end(), notices.begin(), notices.end());
  }
  if (m_pendingPluginNotices.empty()) return;

  // One notification per burst: flush once the writer goes quiet for half a second, or after
  // three seconds of continuous writes, so a per-frame writer cannot spam the stack.
  const auto now = std::chrono::steady_clock::now();
  const bool quiet = now - m_lastPluginNoticeArrival >= std::chrono::milliseconds(500);
  const bool capped = now - m_pluginNoticePendingSince >= std::chrono::seconds(3);
  if (!quiet && !capped) return;

  std::map<std::string, std::vector<std::string>> byPlugin;
  for (const auto& notice : m_pendingPluginNotices) byPlugin[notice.plugin].push_back(notice.name);
  m_pendingPluginNotices.clear();

  auto& loc = Localization::LocalizationManager::GetInstance();
  for (const auto& [plugin, names] : byPlugin) {
    constexpr size_t kMaxListed = 5;
    const size_t shown = names.size() < kMaxListed ? names.size() : kMaxListed;
    std::string list;
    for (size_t i = 0; i < shown; ++i) {
      if (i > 0) list += ", ";
      list += names[i];
    }
    if (names.size() > shown) {
      const auto extra = names.size() - shown;
      list += loc.GetFormatted("framework", "gamesettings_window.plugin_overwrite_more", extra);
    }
    std::string message = loc.GetFormatted("framework", "gamesettings_window.plugin_overwrite_notice", plugin, list);
    message += ' ';
    message += loc.Get("framework", "gamesettings_window.plugin_overwrite_hint");

    SPF_Notification_Params params{};
    params.message = message.c_str();
    params.type = SPF_NOTIFICATION_WARNING;
    params.mode = SPF_NOTIF_MODE_STACK;
    params.duration = 8.0f;
    ShowNotificationEx(&params);
  }
}

void UIManager::RenderAll() {
  // --- Declarative Rendering Logic ---
  auto* mainWindow = dynamic_cast<MainWindow*>(GetWindow("framework", "main_window"));

  const bool isShellVisible = mainWindow && mainWindow->IsVisible();
  const ImGuiID mainDockspaceId = isShellVisible ? mainWindow->GetMainDockspaceID() : 0;

  // --- Master Visibility & Cursor Control Logic ---
  bool isAnyWindowTrulyVisible = false;
  for (const auto& window : m_windows) {
    bool should_render = false;
    if (auto* baseWindow = dynamic_cast<BaseWindow*>(window.get())) {
      should_render = baseWindow->IsVisible() && (!baseWindow->IsDocked() || isShellVisible);
    } else {
      should_render = window->IsVisible();
    }

    if (should_render) {
      isAnyWindowTrulyVisible = true;
      break;
    }
  }

  bool isAnimationPlaying = false;
  if (auto* animController = GameCamera::GameCameraManager::GetInstance().GetDebugAnimationController()) {
    if (animController->GetPlaybackState() == GameCamera::GameCameraDebugAnimation::PlaybackState::Playing) {
      isAnimationPlaying = true;
    }
  }

  if (!isAnyWindowTrulyVisible && !isAnimationPlaying) {
    // If no UI is visible and no animation is playing, reset override.
    // However, we MUST still check if a plugin has programmatically requested a block.
    m_isMouseControlOverridden = false;

    bool axesBlockedByPlugin = m_inputManager->IsProgrammaticMouseAxesBlockRequested();
    bool buttonsBlockedByPlugin = m_inputManager->IsProgrammaticMouseButtonsBlockRequested();
    bool wheelBlockedByPlugin = m_inputManager->IsProgrammaticMouseWheelBlockRequested();

    m_inputManager->SetMouseAxesControl(!axesBlockedByPlugin);
    m_inputManager->SetMouseButtonsControl(!buttonsBlockedByPlugin);
    m_inputManager->SetMouseWheelControl(!wheelBlockedByPlugin);

    ImGui::GetIO().MouseDrawCursor = false;
  } else {
    // Special case: Animation is playing, but no windows are visible.
    // We block the mouse from the game, but we don't draw a cursor.
    if (isAnimationPlaying && !isAnyWindowTrulyVisible) {
      m_isMouseControlOverridden = false;            // Reset override here too
      m_inputManager->SetMouseAxesControl(false);    // Block game camera
      m_inputManager->SetMouseButtonsControl(true);  // Allow buttons
      m_inputManager->SetMouseWheelControl(true);    // Allow wheel
      ImGui::GetIO().MouseDrawCursor = false;        // Don't draw UI cursor
    } else                                           // Normal case: UI is visible.
    {
      // If UI is visible, perform the detailed logic check.
      bool isAnyInteractiveWindowVisible = false;
      for (const auto& window : m_windows) {
        bool should_render = false;
        if (auto* baseWindow = dynamic_cast<BaseWindow*>(window.get())) {
          if (baseWindow->IsDocked()) {
            should_render = isShellVisible;
          } else {
            should_render = baseWindow->IsVisible();
          }
        } else {
          should_render = window->IsVisible();
        }

        if (should_render && window->IsInteractive()) {
          isAnyInteractiveWindowVisible = true;
          break;
        }
      }

      // 1. Determine the automatic state (UI should have control if an interactive window is up OR an animation is playing)
      bool auto_uiShouldHaveControl = isAnyInteractiveWindowVisible || isAnimationPlaying;

      // 2. Apply the toggle override using XOR.
      bool final_uiShouldHaveControl = auto_uiShouldHaveControl ^ m_isMouseControlOverridden;

      // --- Programmatic Blocking (Plugin Requested) ---
      // Plugins can request specific blocking (e.g. for animations).
      // This is additive to the UI control state.
      bool axesBlockedByPlugin = m_inputManager->IsProgrammaticMouseAxesBlockRequested();
      bool buttonsBlockedByPlugin = m_inputManager->IsProgrammaticMouseButtonsBlockRequested();
      bool wheelBlockedByPlugin = m_inputManager->IsProgrammaticMouseWheelBlockRequested();

      // 3. Apply the final state
      ImGui::GetIO().MouseDrawCursor = final_uiShouldHaveControl;

      // Game control is true only if UI doesn't have it AND plugin doesn't block it.
      m_inputManager->SetMouseAxesControl(!final_uiShouldHaveControl && !axesBlockedByPlugin);
      m_inputManager->SetMouseButtonsControl(!final_uiShouldHaveControl && !buttonsBlockedByPlugin);
      m_inputManager->SetMouseWheelControl(!final_uiShouldHaveControl && !wheelBlockedByPlugin);
    }
  }

  // --- Focus Management (Second Frame) ---
  if (!m_windowToFocus.empty()) {
    ImGui::SetWindowFocus(m_windowToFocus.c_str());
    m_windowToFocus.clear();
  }

  // --- Focus Management (First Frame) ---
  if (isShellVisible && !m_wasShellVisibleLastFrame)  // Shell was just opened
  {
    IWindow* windowToFocusPtr = nullptr;
    if (!m_lastFocusedDockedWindowId.empty()) {
      // Find the window pointer from the stored ID
      for (const auto& windowPtr : m_windows) {
        // HACK: This currently only finds framework windows. A more robust solution would be needed
        // to uniquely identify plugin windows if they can also be the last focused.
        if (windowPtr->GetWindowId() == m_lastFocusedDockedWindowId && windowPtr->GetComponentName() == "framework") {
          windowToFocusPtr = windowPtr.get();
          break;
        }
      }
    }

    // If we couldn't find the last focused, or it wasn't set, find the highest priority
    if (!windowToFocusPtr) {
      IWindow* highestPriorityWindow = nullptr;
      int highestPriority = 9999;

      for (const auto& windowPtr : m_windows) {
        if (auto* baseWindow = dynamic_cast<BaseWindow*>(windowPtr.get())) {
          if (baseWindow->IsConfiguredAsDockable() && baseWindow->IsDocked()) {
            if (baseWindow->GetDockPriority() < highestPriority) {
              highestPriority = baseWindow->GetDockPriority();
              highestPriorityWindow = baseWindow;
            }
          }
        }
      }
      windowToFocusPtr = highestPriorityWindow;
    }

    // If we have a window to focus, construct its full ImGui ID and queue it for the next frame.
    if (windowToFocusPtr) {
      m_windowToFocus = std::string(windowToFocusPtr->GetWindowTitle()) + "###" + windowToFocusPtr->GetComponentName() + "_" + windowToFocusPtr->GetWindowId();
    }
  }

  // Render the shell itself if it's visible
  if (isShellVisible) {
    mainWindow->Render();
  }

  // Sort windows by dock priority before rendering
  std::vector<IWindow*> windowsToRender;
  for (const auto& windowPtr : m_windows) {
    if (windowPtr.get() != mainWindow) {
      windowsToRender.push_back(windowPtr.get());
    }
  }

  std::sort(windowsToRender.begin(), windowsToRender.end(), [](IWindow* a, IWindow* b) {
    auto* baseA = dynamic_cast<BaseWindow*>(a);
    auto* baseB = dynamic_cast<BaseWindow*>(b);
    if (baseA && baseB) {
      return baseA->GetDockPriority() < baseB->GetDockPriority();
    }
    return false;
  });

  // --- Pass 1: Render all windows ---
  for (IWindow* window : windowsToRender) {
    RenderWindow(window, mainDockspaceId, isShellVisible);
  }

  // Draws the shared keybind rebind popup on top of everything above, whether it was
  // opened from the native Settings window or from a plugin's own window via the API.
  if (m_keyCapturePopup) m_keyCapturePopup->Render();
  if (m_bindingDetailsPopup) m_bindingDetailsPopup->Render();

  // --- Pass 2: Update focused tab state using robust method ---
  if (isShellVisible) {
    for (IWindow* window : windowsToRender) {
      if (!window->IsVisible()) continue;

      if (auto* baseWindow = dynamic_cast<BaseWindow*>(window)) {
        if (baseWindow->IsConfiguredAsDockable() && baseWindow->IsDocked()) {
          std::string fullId = std::string(baseWindow->GetWindowTitle()) + "###" + baseWindow->GetComponentName() + "_" + baseWindow->GetWindowId();
          ImGuiWindow* imguiWindow = ImGui::FindWindowByName(fullId.c_str());

          if (imguiWindow && imguiWindow->DockNode && imguiWindow->DockNode->TabBar && imguiWindow->DockNode->VisibleWindow == imguiWindow) {
            // This is the currently visible tab in its dock node.
            m_lastFocusedDockedWindowId = baseWindow->GetWindowId();
            break;  // Found the one, stop searching.
          }
        }
      }
    }
  }

  UI::IMESupport::Render();

  ProcessTransitions();

  m_wasShellVisibleLastFrame = isShellVisible;

#if IMGUI_VERSION_NUM >= 19123
  // Report duplicate-ID conflicts to the log (the ImGui overlay stays enabled).
  // Detection is hover-based; log once per conflicting ID, no per-frame spam.
  ImGuiContext* ctx = ImGui::GetCurrentContext();
  if (ctx->HoveredIdPreviousFrameItemCount > 1 && ctx->HoveredIdPreviousFrame != m_lastLoggedConflictId) {
    const char* windowName = (ctx->HoveredWindow != nullptr) ? ctx->HoveredWindow->Name : "<no window>";
    SPF::Logging::LoggerFactory::GetInstance().GetLogger("ImGui")->Error("ID conflict: {} visible items share ID {:#x} in window '{}'", ctx->HoveredIdPreviousFrameItemCount, ctx->HoveredIdPreviousFrame, windowName);
    m_lastLoggedConflictId = ctx->HoveredIdPreviousFrame;
  } else if (ctx->HoveredIdPreviousFrameItemCount <= 1) {
    m_lastLoggedConflictId = 0;
  }
#endif

  // --- UI Click Sound (after all widgets rendered) ---
  UISounds::OnMouseClicked();
}

void UIManager::InitializeImGui() {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;

#if IMGUI_VERSION_NUM >= 19123
  // Route ImGui recoverable errors (Begin/End mismatch, style/ID stack
  // imbalance, widgets outside windows, etc.) into the framework log.
  // On-screen error tooltip is replaced by log output.
  io.ConfigErrorRecoveryEnableTooltip = false;
  ImGui::GetCurrentContext()->ErrorCallback = [](ImGuiContext*, void*, const char* msg) { SPF::Logging::LoggerFactory::GetInstance().GetLogger("ImGui")->Error("{}", msg); };
#endif
  if (m_configService) {
    m_uiScaleFactor = m_configService->GetValue("framework", "settings.scale", 1.0f).get<float>();
  }
  Style::ApplyGameStyle(m_uiScaleFactor);
  // Fresh ImGui context: let Update() apply the resolution-based scale again, even if it did so for a previous context.
  m_lastAppliedScale = -1.0f;
  m_lastLoggedDisplaySize = ImVec2(0.0f, 0.0f);

  auto logger = SPF::Logging::LoggerFactory::GetInstance().GetLogger("UIManager");
  logger->Info("Loading and preparing embedded fonts...");

  // Get Cyrillic glyph ranges.
  const ImWchar* glyph_ranges_cyrillic = io.Fonts->GetGlyphRangesCyrillic();
  const ImWchar* glyph_ranges_chinese = io.Fonts->GetGlyphRangesChineseFull();
  const ImWchar* glyph_ranges_japanese = io.Fonts->GetGlyphRangesJapanese();
  const ImWchar* glyph_ranges_korean = io.Fonts->GetGlyphRangesKorean();

  // Merges all CJK glyph ranges (Chinese, Japanese, Korean) into the font that
  // is currently being built, using the same pixel size as the base font so the
  // glyphs scale consistently.
  auto mergeCjk = [&](float sizePixels) {
    ImFontConfig cjk_config;
    cjk_config.MergeMode = true;
    cjk_config.PixelSnapH = true;
    io.Fonts->AddFontFromMemoryCompressedTTF(Font_NotoSansSCRegular_compressed_data, Font_NotoSansSCRegular_compressed_size, sizePixels, &cjk_config, glyph_ranges_chinese);
    io.Fonts->AddFontFromMemoryCompressedTTF(Font_NotoSansSCRegular_compressed_data, Font_NotoSansSCRegular_compressed_size, sizePixels, &cjk_config, glyph_ranges_japanese);
    io.Fonts->AddFontFromMemoryCompressedTTF(Font_NotoSansKRRegular_compressed_data, Font_NotoSansKRRegular_compressed_size, sizePixels, &cjk_config, glyph_ranges_korean);
  };

  // 1. Main UI Font (Regular) with Cyrillic support
  // This is the default font at index 0 of the font atlas.
  m_fonts["regular"] = io.Fonts->AddFontFromMemoryCompressedTTF(Font_NotoSansRegular_compressed_data, Font_NotoSansRegular_compressed_size, 18.0f, nullptr, glyph_ranges_cyrillic);
  io.FontDefault = m_fonts["regular"];  // Set as default
  logger->Info("Successfully loaded main font (NotoSans-Regular) from memory.");

  // 2. Icon Fonts (Merged with Main Font)
  ImFontConfig icon_config_fa;
  icon_config_fa.MergeMode = true;
  icon_config_fa.PixelSnapH = true;
  static const ImWchar icon_ranges_fa[] = {ICON_MIN_FA, ICON_MAX_FA, 0};
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7_compressed_data, Font_FontAwesome7_compressed_size, 15.0f, &icon_config_fa, icon_ranges_fa);
  logger->Info("Successfully merged FontAwesome7 (Regular) icon font from memory.");

  ImFontConfig icon_config_fab;
  icon_config_fab.MergeMode = true;
  icon_config_fab.PixelSnapH = true;
  static const ImWchar icon_ranges_fab[] = {ICON_MIN_FAB, ICON_MAX_FAB, 0};
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7Brands_compressed_data, Font_FontAwesome7Brands_compressed_size, 15.0f, &icon_config_fab, icon_ranges_fab);
  logger->Info("Successfully merged FontAwesome7 (Brands) icon font from memory.");

  // Merge CJK font
  mergeCjk(18.0f);
  logger->Info("Successfully merged CJK font into the main font.");

  // 3. Typist Fonts (Bold, Italic, etc.)
  m_fonts["bold"] = io.Fonts->AddFontFromMemoryCompressedTTF(Font_NotoSansBold_compressed_data, Font_NotoSansBold_compressed_size, 18.0f, nullptr, glyph_ranges_cyrillic);
  // Merge Font Awesome icons into the bold font
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7_compressed_data, Font_FontAwesome7_compressed_size, 16.0f, &icon_config_fa, icon_ranges_fa);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7Brands_compressed_data, Font_FontAwesome7Brands_compressed_size, 16.0f, &icon_config_fab, icon_ranges_fab);
  logger->Info("Successfully loaded bold font (NotoSans-Bold) and merged icons from memory.");

  // Merge CJK font into bold
  mergeCjk(18.0f);
  logger->Info("Successfully merged CJK font into the bold font.");

  m_fonts["italic"] = io.Fonts->AddFontFromMemoryCompressedTTF(Font_NotoSansItalic_compressed_data, Font_NotoSansItalic_compressed_size, 18.0f, nullptr, glyph_ranges_cyrillic);
  // Merge Font Awesome icons
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7_compressed_data, Font_FontAwesome7_compressed_size, 16.0f, &icon_config_fa, icon_ranges_fa);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7Brands_compressed_data, Font_FontAwesome7Brands_compressed_size, 16.0f, &icon_config_fab, icon_ranges_fab);
  // Merge CJK font into italic
  mergeCjk(18.0f);
  logger->Info("Successfully loaded italic font (NotoSans-Italic) and merged icons.");

  m_fonts["bold_italic"] = io.Fonts->AddFontFromMemoryCompressedTTF(Font_NotoSansBoldItalic_compressed_data, Font_NotoSansBoldItalic_compressed_size, 18.0f, nullptr, glyph_ranges_cyrillic);
  // Merge Font Awesome icons
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7_compressed_data, Font_FontAwesome7_compressed_size, 16.0f, &icon_config_fa, icon_ranges_fa);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7Brands_compressed_data, Font_FontAwesome7Brands_compressed_size, 16.0f, &icon_config_fab, icon_ranges_fab);
  // Merge CJK font into bold-italic
  mergeCjk(18.0f);
  logger->Info("Successfully loaded bold-italic font (NotoSans-BoldItalic) and merged icons.");

  m_fonts["medium"] = io.Fonts->AddFontFromMemoryCompressedTTF(Font_NotoSansMedium_compressed_data, Font_NotoSansMedium_compressed_size, 18.0f, nullptr, glyph_ranges_cyrillic);
  // Merge Font Awesome icons into the medium font
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7_compressed_data, Font_FontAwesome7_compressed_size, 16.0f, &icon_config_fa, icon_ranges_fa);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7Brands_compressed_data, Font_FontAwesome7Brands_compressed_size, 16.0f, &icon_config_fab, icon_ranges_fab);
  // Merge CJK font into medium
  mergeCjk(18.0f);
  logger->Info("Successfully loaded medium font (NotoSans-Medium) and merged icons from memory.");

  m_fonts["medium_italic"] = io.Fonts->AddFontFromMemoryCompressedTTF(Font_NotoSansMediumItalic_compressed_data, Font_NotoSansMediumItalic_compressed_size, 18.0f, nullptr, glyph_ranges_cyrillic);
  // Merge Font Awesome icons
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7_compressed_data, Font_FontAwesome7_compressed_size, 16.0f, &icon_config_fa, icon_ranges_fa);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7Brands_compressed_data, Font_FontAwesome7Brands_compressed_size, 16.0f, &icon_config_fab, icon_ranges_fab);
  // Merge CJK font into medium-italic
  mergeCjk(18.0f);
  logger->Info("Successfully loaded medium-italic font (NotoSans-MediumItalic) and merged icons.");

  // 4. Heading Fonts (Medium)
  m_fonts["h1"] = io.Fonts->AddFontFromMemoryCompressedTTF(Font_NotoSansMedium_compressed_data, Font_NotoSansMedium_compressed_size, 24.0f, nullptr, glyph_ranges_cyrillic);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7_compressed_data, Font_FontAwesome7_compressed_size, 20.0f, &icon_config_fa, icon_ranges_fa);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7Brands_compressed_data, Font_FontAwesome7Brands_compressed_size, 20.0f, &icon_config_fab, icon_ranges_fab);
  // Merge CJK font into h1
  mergeCjk(24.0f);

  m_fonts["h2"] = io.Fonts->AddFontFromMemoryCompressedTTF(Font_NotoSansMedium_compressed_data, Font_NotoSansMedium_compressed_size, 22.0f, nullptr, glyph_ranges_cyrillic);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7_compressed_data, Font_FontAwesome7_compressed_size, 18.0f, &icon_config_fa, icon_ranges_fa);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7Brands_compressed_data, Font_FontAwesome7Brands_compressed_size, 18.0f, &icon_config_fab, icon_ranges_fab);
  // Merge CJK font into h2
  mergeCjk(22.0f);

  m_fonts["h3"] = io.Fonts->AddFontFromMemoryCompressedTTF(Font_NotoSansMedium_compressed_data, Font_NotoSansMedium_compressed_size, 20.0f, nullptr, glyph_ranges_cyrillic);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7_compressed_data, Font_FontAwesome7_compressed_size, 16.0f, &icon_config_fa, icon_ranges_fa);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7Brands_compressed_data, Font_FontAwesome7Brands_compressed_size, 16.0f, &icon_config_fab, icon_ranges_fab);
  // Merge CJK font into h3
  mergeCjk(20.0f);

  // New Large Bold Font for Main Headers
  m_fonts["h1_large_bold"] = io.Fonts->AddFontFromMemoryCompressedTTF(Font_NotoSansBold_compressed_data, Font_NotoSansBold_compressed_size, 32.0f, nullptr, glyph_ranges_cyrillic);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7_compressed_data, Font_FontAwesome7_compressed_size, 28.0f, &icon_config_fa, icon_ranges_fa);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7Brands_compressed_data, Font_FontAwesome7Brands_compressed_size, 28.0f, &icon_config_fab, icon_ranges_fab);
  // Merge CJK font into h1_large_bold
  mergeCjk(32.0f);

  logger->Info("Successfully loaded heading fonts (h1, h2, h3, h1_large_bold) and merged icons.");

  // 5. Monospaced Font
  m_fonts["monospace"] = io.Fonts->AddFontFromMemoryCompressedTTF(Font_RobotoMonoRegular_compressed_data, Font_RobotoMonoRegular_compressed_size, 17.0f, nullptr, io.Fonts->GetGlyphRangesDefault());
  // Merge Font Awesome icons
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7_compressed_data, Font_FontAwesome7_compressed_size, 15.0f, &icon_config_fa, icon_ranges_fa);
  io.Fonts->AddFontFromMemoryCompressedTTF(Font_FontAwesome7Brands_compressed_data, Font_FontAwesome7Brands_compressed_size, 15.0f, &icon_config_fab, icon_ranges_fab);
  // Merge CJK font into monospace
  mergeCjk(17.0f);
  logger->Info("Successfully loaded monospaced font (RobotoMono-Regular) and merged icons.");
}

void UIManager::ShutdownImGui() {
  if (ImGui::GetCurrentContext()) {
    ImGui::DestroyContext();
  }
}

void* UIManager::CreatePluginTexture(const void* data, size_t size, int* out_width, int* out_height) {
  if (!m_renderer) {
    auto logger = LoggerFactory::GetInstance().GetLogger("UIManager");
    if (logger) logger->Error("Cannot create texture: Renderer is not initialized.");
    return nullptr;
  }

  auto texture = m_renderer->CreateTextureFromMemory(static_cast<const unsigned char*>(data), size);
  if (!texture) {
    return nullptr;
  }

  void* handle = texture->GetHandle();
  if (out_width) *out_width = static_cast<int>(texture->GetWidth());
  if (out_height) *out_height = static_cast<int>(texture->GetHeight());

  m_pluginTextures[handle] = std::move(texture);
  return handle;
}

void* UIManager::CreatePluginTextureFromFile(const char* file_path, int* out_width, int* out_height) {
  std::ifstream file(file_path, std::ios::binary | std::ios::ate);
  if (!file) {
    auto logger = LoggerFactory::GetInstance().GetLogger("UIManager");
    if (logger) logger->Error("Cannot create texture: Failed to open file '{}'", file_path);
    return nullptr;
  }

  std::streamsize size = file.tellg();
  file.seekg(0, std::ios::beg);

  std::vector<unsigned char> buffer(static_cast<size_t>(size));
  if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
    return nullptr;
  }

  return CreatePluginTexture(buffer.data(), buffer.size(), out_width, out_height);
}

void UIManager::DestroyPluginTexture(void* texture_id) {
  auto it = m_pluginTextures.find(texture_id);
  if (it != m_pluginTextures.end()) {
    m_pluginTextures.erase(it);
  }
}

ImFont* UIManager::LoadPluginFontFromMemory(const std::string& name, const void* data, size_t data_size, float size_pixels, bool merge, const uint16_t* ranges) {
  if (m_fonts.count(name)) return m_fonts[name];

  FontRequest req;
  req.name = name;
  req.data.assign(static_cast<const unsigned char*>(data), static_cast<const unsigned char*>(data) + data_size);
  req.size_pixels = size_pixels;
  req.merge = merge;
  req.isMemory = true;

  uint32_t magic = *(const uint32_t*)data;
  req.isCompressed = (magic != 0x00010000 && magic != 0x4F54544F);

  if (ranges) {
    const uint16_t* r = ranges;
    while (*r) {
      req.ranges.push_back(*r++);
      req.ranges.push_back(*r++);
    }
    req.ranges.push_back(0);
  }

  m_pendingFontRequests.push_back(std::move(req));
  m_fontAtlasRebuildPending = true;
  return nullptr;  // Will be available next frame
}

ImFont* UIManager::LoadPluginFontFromFile(const std::string& name, const std::string& path, float size_pixels, bool merge, const uint16_t* ranges) {
  if (m_fonts.count(name)) return m_fonts[name];

  FontRequest req;
  req.name = name;
  req.path = path;
  req.size_pixels = size_pixels;
  req.merge = merge;
  req.isMemory = false;
  req.isCompressed = false;

  if (ranges) {
    const uint16_t* r = ranges;
    while (*r) {
      req.ranges.push_back(*r++);
      req.ranges.push_back(*r++);
    }
    req.ranges.push_back(0);
  }

  m_pendingFontRequests.push_back(std::move(req));
  m_fontAtlasRebuildPending = true;
  return nullptr;  // Will be available next frame
}

void UIManager::OnPluginLoaded(const Events::OnPluginDidLoad& e) {
  auto logger = LoggerFactory::GetInstance().GetLogger("UIManager");
  if (logger) logger->Info("Plugin '{}' loaded, creating its windows...", e.pluginName);

  if (!m_allUIConfigs) return;

  auto componentConfigIt = m_allUIConfigs->find(e.pluginName);
  if (componentConfigIt == m_allUIConfigs->end()) return;

  const auto& config = componentConfigIt->second;
  if (config.contains("windows")) {
    for (auto const& [windowId, windowConfig] : config["windows"].items()) {
      logger->Info("Creating declared window: '{}' for component '{}'", windowId, e.pluginName);
      // For now, all non-framework windows are PluginProxyWindows.
      auto window = std::make_shared<PluginProxyWindow>(e.pluginName, windowId);
      RegisterWindow(window);
    }
  }
}

void UIManager::OnPluginUnloaded(const Events::OnPluginWillBeUnloaded& e) {
  auto logger = LoggerFactory::GetInstance().GetLogger("UIManager");
  if (logger) logger->Info("Plugin '{}' unloading, destroying its windows...", e.pluginName);
  DestroyWindowsForOwner(e.pluginName);
}

void UIManager::OnReleaseNotesReceived(const System::ChangelogData& data) {
  auto logger = LoggerFactory::GetInstance().GetLogger("UIManager");
  logger->Info("Release notes received: '{}'. Showing welcome window.", data.title);

  auto welcomeWindow = dynamic_cast<WelcomeWindow*>(GetWindow("framework", "welcome_window"));

  // Create it if it doesn't exist (e.g. if it wasn't a NewInstall but an Update)
  if (!welcomeWindow) {
    auto sharedWelcome = std::make_shared<WelcomeWindow>("framework", "welcome_window");
    RegisterWindow(sharedWelcome);
    welcomeWindow = sharedWelcome.get();
  }

  if (welcomeWindow) {
    welcomeWindow->SetUpdateContent(data.markdown);
    welcomeWindow->SetVisibility(true);
  }
}

void UIManager::DestroyWindowsForOwner(const std::string& owner) {
  // Save settings for all windows belonging to this owner before removing them.
  // This ensures positions, sizes, and visibility are persisted to the config service.
  bool hasWindows = false;
  for (const auto& window : m_windows) {
    if (window && window->GetComponentName() == owner && window->IsPersistent()) {
      m_configService->SetValue(owner, "ui.windows." + window->GetWindowId(), window->GetCurrentSettings());
      hasWindows = true;
    }
  }

  if (hasWindows) {
    // Force save to disk immediately so reloading the plugin mid-session picks up latest state
    m_configService->SaveAllDirty();
  }

  std::erase_if(m_windows, [&](const std::shared_ptr<IWindow>& window) { return window->GetComponentName() == owner; });
}

bool UIManager::OnSettingChanged(const std::string& systemName, const std::string& componentName, const std::string& keyPath, const nlohmann::ordered_json& newValue) {
  if (systemName == "settings" && componentName == "framework" && keyPath == "scale") {
    float newScale = 1.0f;
    const nlohmann::ordered_json* val = &newValue;
    if (newValue.is_object() && newValue.contains("_value")) {
      val = &newValue["_value"];
    }
    if (val->is_number()) {
      newScale = val->get<float>();
    }
    if (newScale != m_uiScaleFactor) {
      m_uiScaleFactor = newScale;
    }
    return true;
  }

  if (systemName != "ui") {
    return false;  // This component only handles UI settings.
  }

  // Example keyPath: "windows.main_window.is_visible"
  static const std::string prefix = "windows.";
  if (keyPath.rfind(prefix, 0) != 0) {
    return false;  // Not a window setting.
  }

  std::string windowIdAndProp = keyPath.substr(prefix.length());
  size_t lastDot = windowIdAndProp.rfind('.');
  if (lastDot == std::string::npos) {
    return false;  // Malformed key path.
  }

  std::string windowId = windowIdAndProp.substr(0, lastDot);
  std::string propertyName = windowIdAndProp.substr(lastDot + 1);

  IWindow* window = GetWindow(componentName, windowId);
  if (window) {
    // Create a mini-json with just the changed property to pass to the window
    nlohmann::ordered_json settingUpdate;
    const nlohmann::ordered_json* valueToApply = &newValue;
    if (newValue.is_object() && newValue.contains("_value")) {
      valueToApply = &newValue["_value"];
    }
    settingUpdate[propertyName] = *valueToApply;
    window->ApplySettings(settingUpdate);
    return true;  // The setting was handled.
  }

  return false;  // A UI setting, but for a window that doesn't exist.
}

void UIManager::NotifyInputCaptured(const Input::InputCaptured& e) {
  if (m_keyCapturePopup) m_keyCapturePopup->OnInputCaptured(e);
}

void UIManager::NotifyInputCaptureCancelled(const Input::InputCaptureCancelled& e) {
  if (m_keyCapturePopup) m_keyCapturePopup->OnInputCaptureCancelled(e);
}

void UIManager::NotifyInputCaptureConflict(const Input::InputCaptureConflict& e) {
  if (m_keyCapturePopup) m_keyCapturePopup->OnInputCaptureConflict(e);
}

void UIManager::NotifyUpdateCheckCompleted(const Events::OnUpdateCheckCompleted& e) {
  auto& loc = Localization::LocalizationManager::GetInstance();
  auto logger = LoggerFactory::GetInstance().GetLogger("UIManager");
  if (e.result.success && e.result.data.has_value()) {
    const auto& data = e.result.data.value();
    logger->Debug("Update check completed. Available: {}", data.updateAvailable);

    if (data.updateAvailable) {
      const bool showNotifications = m_configService->GetValue("framework", "settings.show_update_notifications", true).get<bool>();
      logger->Debug("Update notifications enabled (Framework): {}", showNotifications);

      if (showNotifications) {
        logger->Info("Showing update notification...");
        std::string versionStr = "v." + e.result.data->latestVersion.full;
        std::string updateMsg = loc.GetFormatted("framework", "main_window.update_available_notification", "SPF Framework", versionStr);
        SPF_Notification_Params params{};
        params.message = updateMsg.c_str();
        params.type = SPF_NOTIFICATION_INFO;
        params.mode = SPF_NOTIF_MODE_TOP;
        params.duration = 5.0f;
        UIManager::GetInstance().ShowNotificationEx(&params);
      } else {
        logger->Debug("Update notifications are disabled in settings.");
      }
    }
  } else if (!e.result.success) {
    logger->Warn("Update check failed: {}", e.result.errorMessage.value_or("unknown error"));
  }

  for (const auto& window : m_windows) {
    window->OnUpdateCheckCompleted(e);
  }
}

void UIManager::NotifyPatronsFetchCompleted(const Events::OnPatronsFetchCompleted& e) {
  for (const auto& window : m_windows) {
    window->OnPatronsFetchCompleted(e);
  }
}

void UIManager::NotifyUsageTrackingCompleted(const Events::OnUsageTrackingCompleted& e) {}

void UIManager::NotifyPluginUpdateAvailable(const Events::OnPluginUpdateAvailable& e) {
  m_pluginUpdates[e.pluginId] = e;

  auto& loc = Localization::LocalizationManager::GetInstance();
  auto logger = LoggerFactory::GetInstance().GetLogger("UIManager");
  logger->Info("Update available for plugin {}: {} -> {}", e.pluginName, e.currentVersion, e.latestVersion);

  bool showNotifications = m_configService->GetValue("framework", "settings.show_update_notifications", true).get<bool>();
  logger->Debug("Update notifications enabled (Plugin): {}", showNotifications);

  if (showNotifications) {
    logger->Info("Showing update notification...");
    std::string updateMsg = loc.GetFormatted("framework", "main_window.update_available_notification", e.pluginName, e.latestVersion);
    SPF_Notification_Params params{};
    params.message = updateMsg.c_str();
    params.type = SPF_NOTIFICATION_INFO;
    params.mode = SPF_NOTIF_MODE_TOP;
    params.duration = 5.0f;
    UIManager::GetInstance().ShowNotificationEx(&params);
  } else {
    logger->Debug("Update notifications are disabled in settings.");
  }
}

void UIManager::CreateAndRegisterFrameworkWindows() {
  // Ensure dependencies are valid
  assert(m_eventManager);
  assert(m_inputManager);
  assert(m_configService);
  assert(m_keyBindsManager);
  assert(m_pluginManager);
  assert(m_loggerFactory);
  assert(m_telemetryService);

  // Prepare log levels for SettingsWindow
  std::vector<std::string> logLevels;
  for (const auto& level : SPF::Logging::GetAllLogLevels()) {
    logLevels.push_back(SPF::Logging::LogLevelToString(level));
  }

  // Create and register framework-owned windows.
  // The order here matters for potential window layering or initial focus.

  // Main Window
  auto mainWindow = std::make_shared<MainWindow>(*m_eventManager, *m_inputManager, *m_keyBindsManager, *m_configService, *m_telemetryService);
  RegisterWindow(mainWindow);

  // Logger Window
  auto loggerWindow = std::make_shared<LoggerWindow>("framework", "logger_window", *m_configService);
  RegisterWindow(loggerWindow);

  // Plugins Window
  auto pluginsWindow = std::make_shared<PluginsWindow>("framework", "plugins_window", *m_configService, *m_eventManager);
  RegisterWindow(pluginsWindow);

  // Settings Window
  auto settingsWindow = std::make_shared<SettingsWindow>("framework", "settings_window", *m_configService, logLevels, *m_eventManager);
  RegisterWindow(settingsWindow);

  // Hooks Window
  auto hooksWindow = std::make_shared<HooksWindow>("framework", "hooks_window", *this, *m_eventManager);
  RegisterWindow(hooksWindow);

  // Telemetry Window
  auto telemetryWindow = std::make_shared<TelemetryWindow>("framework", "telemetry_window", *m_telemetryService);
  RegisterWindow(telemetryWindow);

  // Tools Window (console + game log)
  auto toolsWindow = std::make_shared<ToolsWindow>("framework", "tools_window", *m_eventManager);
  RegisterWindow(toolsWindow);

  // Camera Window
  auto cameraWindow = std::make_shared<CameraWindow>("framework", "camera_window", GameCamera::GameCameraManager::GetInstance());
  RegisterWindow(cameraWindow);

  // Info Window
  auto infoWindow = std::make_shared<InfoWindow>("framework", "info_window");
  RegisterWindow(infoWindow);

  // Game World Window
  auto gameWorldWindow = std::make_shared<GameWorldWindow>("framework", "gameworld_window", Data::GameData::GameWorldService::GetInstance());
  RegisterWindow(gameWorldWindow);

  // Climate Window
  auto climateWindow = std::make_shared<ClimateWindow>("framework", "climate_window", Data::GameData::ClimateService::GetInstance());
  RegisterWindow(climateWindow);

  // Sound Window
  auto soundWindow = std::make_shared<SoundWindow>("framework", "sound_window", Data::GameData::SoundService::GetInstance());
  RegisterWindow(soundWindow);

  // Economy Window
  auto economyWindow = std::make_shared<EconomyWindow>("framework", "economy_window", Data::GameData::EconomyService::GetInstance());
  RegisterWindow(economyWindow);

  // Game Settings Window (all cvars: set/save/revert/reset)
  auto gameSettingsWindow = std::make_shared<GameSettingsWindow>("framework", "gamesettings_window", Data::GameData::GameSettingsService::GetInstance());
  RegisterWindow(gameSettingsWindow);

  // Notifications (Global) — must be created before the status check block below,
  // because Updated fires ShowNotificationEx which needs m_notificationWindow.
  m_notificationWindow = std::make_shared<NotificationWindow>("framework", "notification_popup");
  RegisterWindow(m_notificationWindow);

  // Welcome Window - Only created and registered on fresh installation or framework update
  const auto& fwInfo = System::EnvironmentManager::GetInstance().GetFrameworkInfo();
  if (fwInfo.installStatus == System::InstallationStatus::NewInstall) {
    auto welcomeWindow = std::make_shared<WelcomeWindow>("framework", "welcome_window");
    welcomeWindow->SetVisibility(true);
    RegisterWindow(welcomeWindow);
  } else if (fwInfo.installStatus == System::InstallationStatus::Updated) {
    // If updated, we request release notes from the server.
    // When they arrive, OnReleaseNotesReceived will show the window.
    m_communicationManager->RequestReleaseNotesFetch();
  }

  // Apply initial developer mode filter
  bool initialDevMode = m_configService->GetValue("framework", "settings.framework.developer_mode", false).get<bool>();
  ApplyDeveloperMode(initialDevMode);

  // Trigger update check on startup
  if (!System::EnvironmentManager::GetInstance().GetFrameworkInfo().version.empty()) {
    m_eventManager->System.OnRequestUpdateCheck.Call({});
    m_communicationManager->RequestPluginUpdateChecks();
  }
}

}  // namespace SPF::UI
