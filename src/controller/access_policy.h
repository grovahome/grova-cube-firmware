#pragma once

#include <stdint.h>
#include <string.h>

// The transport supplies the role. Never infer authority from a command field.
namespace founderAccess {
enum class Role : uint8_t { None, Viewer, Operator, Administrator };

inline bool mayCommand(Role role, const char* command, bool mqtt) {
  if (!command || (role != Role::Operator && role != Role::Administrator)) return false;
  struct Permission {
    const char* name;
    Role minimum;
    bool mqtt;
  };
  static const Permission permissions[] = {
      {"set_rest_mode", Role::Operator, true},
      {"stop_all", Role::Operator, true},
      {"set_device", Role::Operator, true},
      {"run_device", Role::Operator, true},
      {"stop_device", Role::Operator, true},
      {"set_fan_manual", Role::Operator, true},
      {"apply_actions", Role::Operator, false},
      {"test_output", Role::Administrator, false},
      {"configure_equipment", Role::Administrator, false},
      {"reset_equipment", Role::Administrator, false},
      {"restore_equipment", Role::Administrator, false},
      {"profile_phase", Role::Administrator, false},
      {"repair_pump_budget", Role::Administrator, false},
      {"repair_fan_policy", Role::Administrator, false},
      {"usage_meter", Role::Administrator, false},
      {"confirm_sensor_replacement", Role::Administrator, false},
      {"set_sensor_offset", Role::Administrator, false},
      {"reset_sensor_offsets", Role::Administrator, false},
      {"set_climate_inputs", Role::Administrator, false},
      {"save_virtual_sensor", Role::Administrator, false},
      {"delete_virtual_sensor", Role::Administrator, false},
      {"reset_virtual_sensors", Role::Administrator, false},
      {"restore_virtual_sensors", Role::Administrator, false},
      {"set_targets", Role::Administrator, true},
      {"set_rtc_config", Role::Administrator, true},
      {"set_display_config", Role::Administrator, true},
      {"set_manual_time", Role::Administrator, false},
      {"set_schedule_timezone", Role::Administrator, false},
      {"reset_climate_targets", Role::Administrator, false},
      {"set_dashboard_layout", Role::Administrator, false},
      {"reset_dashboard_layout", Role::Administrator, false},
      {"set_history_retention", Role::Administrator, false},
      {"set_mqtt_config", Role::Administrator, false},
      {"set_mqtt_inputs", Role::Administrator, false},
      {"restore_mqtt_inputs", Role::Administrator, false},
      {"set_ota_hostname", Role::Administrator, false},
      {"restore_setting", Role::Administrator, false},
      {"set_fan_auto", Role::None, false},
      {"set_fan_policy", Role::None, false},
  };
  for (const auto& entry : permissions) {
    if (!strcmp(command, entry.name)) {
      return entry.minimum != Role::None && role >= entry.minimum && (!mqtt || entry.mqtt);
    }
  }
  return false;
}

// Classification occurs before WebServer dispatch, including shared setup
// handlers. Specific control operations are checked again after JSON parsing.
inline bool mayRequest(Role role, bool post, const char* path) {
  if (role == Role::None || role > Role::Administrator || !path) return false;
  if (!post) {
    static const char* const reads[] = {
        "/", "/api/status", "/api/v1/status", "/api/v1/signals", "/api/v1/events",
        "/api/v1/history", "/api/v1/history/daily", "/api/v1/history/weekly",
        "/api/v1/history/monthly", "/api/v1/history/summary", "/api/v1/dashboard/layout",
        "/api/v1/profiles/catalog",
    };
    for (const char* read : reads) if (!strcmp(path, read)) return true;
  } else if (!strcmp(path, "/api/v1/control")) {
    return role >= Role::Operator;
  }
  return role == Role::Administrator;
}
}  // namespace founderAccess
