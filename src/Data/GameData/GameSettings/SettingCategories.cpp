#include "SPF/Data/GameData/GameSettings/SettingCategories.hpp"

#include "SPF/Data/GameData/GameSettings/ControlsSiiParser.hpp"
#include "SPF/Data/GameData/GameSettings/SettingValue.hpp"
#include "SPF/SPF_API/SPF_GameSettings_API.h"

#include <algorithm>
#include <iterator>
#include <string_view>

namespace SPF::Data::GameData::GameSettings {

namespace {

struct Rule {
  std::string_view text;
  SPF_GSet_Category category;
};

// The game does not expose which Options page a setting belongs to: this table is
// maintained by hand. Names are the ones written to config.cfg (31 characters at most).
constexpr Rule kExactNames[] = {
  // Accessibility
  {"g_steer_autocenter", SPF_GSET_CATEGORY_ACCESSIBILITY},
  {"i_controller_cursor_speed", SPF_GSET_CATEGORY_ACCESSIBILITY},
  // Online
  {"g_online_billboards", SPF_GSET_CATEGORY_ONLINE},
  {"g_online_loading_screens", SPF_GSET_CATEGORY_ONLINE},
  {"g_news", SPF_GSET_CATEGORY_ONLINE},
  // Controls
  {"g_hshifter_layout", SPF_GSET_CATEGORY_CONTROLS},
  {"g_color_feedback", SPF_GSET_CATEGORY_CONTROLS},
  {"g_hshifter_layout_shifting", SPF_GSET_CATEGORY_CONTROLS},
  {"g_hshifter_split", SPF_GSET_CATEGORY_CONTROLS},
  {"g_hshifter_synchronized", SPF_GSET_CATEGORY_CONTROLS},
  {"g_steer_anim_range", SPF_GSET_CATEGORY_CONTROLS},
  {"g_pedal_clutch_range", SPF_GSET_CATEGORY_CONTROLS},
  // Audio
  {"s_bus_passengers_enabled", SPF_GSET_CATEGORY_AUDIO},
  {"s_rumble_enabled", SPF_GSET_CATEGORY_AUDIO},
  {"s_reverse_enabled", SPF_GSET_CATEGORY_AUDIO},
  {"s_output_driver", SPF_GSET_CATEGORY_AUDIO},
  {"s_suspend_sound", SPF_GSET_CATEGORY_AUDIO},
  {"g_voice_navigation", SPF_GSET_CATEGORY_AUDIO},
  {"g_voice_navigation_pack", SPF_GSET_CATEGORY_AUDIO},
  {"g_speed_warning", SPF_GSET_CATEGORY_AUDIO},
  // Interface
  {"g_lang", SPF_GSET_CATEGORY_INTERFACE},
  {"g_adviser_keep_hidden", SPF_GSET_CATEGORY_INTERFACE},
  {"g_adviser_auto_parking", SPF_GSET_CATEGORY_INTERFACE},
  {"g_reg_setting", SPF_GSET_CATEGORY_INTERFACE},
  {"g_proximity_exploration", SPF_GSET_CATEGORY_INTERFACE},
  {"g_cutscenes", SPF_GSET_CATEGORY_INTERFACE},
  {"g_heavy_cargo_popup", SPF_GSET_CATEGORY_INTERFACE},
  {"g_mp_name_tags", SPF_GSET_CATEGORY_INTERFACE},
  {"g_mph", SPF_GSET_CATEGORY_INTERFACE},
  {"g_pounds", SPF_GSET_CATEGORY_INTERFACE},
  {"g_fahrenheit", SPF_GSET_CATEGORY_INTERFACE},
  {"g_psi", SPF_GSET_CATEGORY_INTERFACE},
  {"g_gallon", SPF_GSET_CATEGORY_INTERFACE},
  {"g_mpg", SPF_GSET_CATEGORY_INTERFACE},
  {"g_currency", SPF_GSET_CATEGORY_INTERFACE},
  {"g_clock_24", SPF_GSET_CATEGORY_INTERFACE},
  {"g_mirrors_keep_hidden", SPF_GSET_CATEGORY_INTERFACE},
  {"g_gps_navigation", SPF_GSET_CATEGORY_INTERFACE},
  {"g_gps_routing_mode", SPF_GSET_CATEGORY_INTERFACE},
  {"g_ui_map_align", SPF_GSET_CATEGORY_INTERFACE},
  {"g_hud_speed_limit", SPF_GSET_CATEGORY_INTERFACE},
  {"g_hud_speed_warning", SPF_GSET_CATEGORY_INTERFACE},
  {"g_hud_notifications_keep_hidden", SPF_GSET_CATEGORY_INTERFACE},
  {"g_show_tutorial_hints", SPF_GSET_CATEGORY_INTERFACE},
  {"g_name_localization", SPF_GSET_CATEGORY_INTERFACE},
  {"g_name_localization_secondary", SPF_GSET_CATEGORY_INTERFACE},
  // Gameplay
  {"g_police", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_cam_steering", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_cam_steering_value", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_cam_steering_reverse", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_cam_blinker", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_cam_physics", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_cam_physics_value", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_camera_horizon_lock", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_cam_fov_speed", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_cam_auto_center_delay", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_cam_auto_move_speed", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_cam_interior_zoom", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_show_game_blockers", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_blind_spot", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_trans", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_adaptive_shift", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_brake_intensity", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_toy_physics", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_anti_slip", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_trailer_cables_mode", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_fatigue", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_mandatory_break", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_time_zones", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_bad_weather_factor", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_road_events", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_parking_difficulty", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_trailer_advanced_coupling", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_park_brake_init", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_throttle_double_tap", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_intelligent_transmission", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_hardcore_simulation", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_fuel_simulation", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_truck_stability", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_trailer_stability", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_suspension_stiffness", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_cabin_suspension_stiffness", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_driveshaft_torque", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_retarder_auto", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_motor_brake_auto", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_hill_brake_assist", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_engine_start_auto", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_axle_drop_auto", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_use_speed_limiter", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_cruise_control_grid", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_cruise_control_smart", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_blinker_auto_off", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_automatic_headlights", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_automatic_high_beams", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_auto_diff_lock", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_acc", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_emergency_brake", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_emergency_brake_mode", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_lane_assistant", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_rain_sensor", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_abs", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_bumps", SPF_GSET_CATEGORY_GAMEPLAY},
  {"g_job_distance", SPF_GSET_CATEGORY_GAMEPLAY},
  // Graphics
  {"g_gfx_quality", SPF_GSET_CATEGORY_GRAPHICS},
  {"g_auto_traffic_headlights", SPF_GSET_CATEGORY_GRAPHICS},
  {"g_light_span_factor", SPF_GSET_CATEGORY_GRAPHICS},
  {"g_pedestrian", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_taa_tuning", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_taa_luma_sharpen", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_deferred_mirrors", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_far_shadow_disable", SPF_GSET_CATEGORY_GRAPHICS},
  {"g_gfx_advanced", SPF_GSET_CATEGORY_GRAPHICS},
  {"g_reflection", SPF_GSET_CATEGORY_GRAPHICS},
  {"g_reflection_scale", SPF_GSET_CATEGORY_GRAPHICS},
  {"g_rain_reflection", SPF_GSET_CATEGORY_GRAPHICS},
  {"g_grass_density", SPF_GSET_CATEGORY_GRAPHICS},
  {"g_veg_detail", SPF_GSET_CATEGORY_GRAPHICS},
  {"g_light_distance_factor", SPF_GSET_CATEGORY_GRAPHICS},
  {"g_vehicle_flare_lights", SPF_GSET_CATEGORY_GRAPHICS},
  {"t_limit_fps", SPF_GSET_CATEGORY_GRAPHICS},
  {"t_limit_fps_inactive", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_mode_width", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_mode_height", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_mode_refresh", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_fullscreen", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_vsync", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_scale_x", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_scale_y", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_aa", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_ssao", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_sunshafts", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_normal_maps", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_anisotropy_factor", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_texture_detail", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_sun_shadow_quality", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_sun_shadow_texture_size", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_interior_shadow", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_fake_shadows", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_peak_brightness", SPF_GSET_CATEGORY_GRAPHICS},
};

constexpr Rule kPrefixes[] = {
  {"g_chat_", SPF_GSET_CATEGORY_INTERFACE},
  {"g_eye_", SPF_GSET_CATEGORY_CONTROLS},
  {"s_reverb_", SPF_GSET_CATEGORY_AUDIO},
  {"s_noise_", SPF_GSET_CATEGORY_AUDIO},
  {"s_cb_radio_", SPF_GSET_CATEGORY_AUDIO},
  {"r_dof", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_sdr_display_", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_hdr_display_", SPF_GSET_CATEGORY_GRAPHICS},
  {"r_mirror_", SPF_GSET_CATEGORY_GRAPHICS},
};

// H-shifter positions (gear1 and up), toggles (gearsel*) and the two automatic gearbox positions.
// They are assigned on the Controls page. gear0 is "Shift To Neutral", on Keys & Buttons.
bool IsShifterPosition(std::string_view name) {
  if (name == "drive" || name == "reverse" || name.starts_with("gearsel")) return true;
  return name.size() > 4 && name.starts_with("gear") && name[4] >= '1' && name[4] <= '9';
}

}  // namespace

SPF_GSet_Category CategoryOfSetting(std::string_view name) {
  name = ClampName(name);

  const auto exact = std::find_if(std::begin(kExactNames), std::end(kExactNames), [&](const Rule& rule) { return rule.text == name; });
  if (exact != std::end(kExactNames)) return exact->category;

  const auto prefix = std::find_if(std::begin(kPrefixes), std::end(kPrefixes), [&](const Rule& rule) { return name.starts_with(rule.text); });
  if (prefix != std::end(kPrefixes)) return prefix->category;

  if (name.starts_with("s_") && (name.ends_with("_volume") || name.ends_with("_mute"))) return SPF_GSET_CATEGORY_AUDIO;
  return SPF_GSET_CATEGORY_UNKNOWN;
}

SPF_GSet_Category CategoryOfControl(ControlKind kind, std::string_view name) {
  if (name == "c_minvert") return SPF_GSET_CATEGORY_GAMEPLAY;  // "Invert mouse", in the camera options.
  if (kind == ControlKind::Mix && IsShifterPosition(name)) return SPF_GSET_CATEGORY_CONTROLS;
  return kind == ControlKind::Mix ? SPF_GSET_CATEGORY_KEYS_BUTTONS : SPF_GSET_CATEGORY_CONTROLS;
}

}  // namespace SPF::Data::GameData::GameSettings
