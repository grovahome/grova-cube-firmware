#pragma once

#include <stdint.h>
#include <string.h>

// The transport supplies the role. Never infer authority from a command field.
namespace founderAccess {
enum class Role : uint8_t { None, Viewer, Operator, Administrator };

enum class Command : uint8_t {
  Unknown, SetRestMode, StopAll, SetDevice, RunDevice, StopDevice, SetFanManual, ApplyActions,
  TestOutput, ConfigureEquipment, ResetEquipment, RestoreEquipment, ProfilePhase,
  RepairPumpBudget, RepairFanPolicy, UsageMeter, ConfirmSensorReplacement, SetSensorOffset,
  ResetSensorOffsets, SetClimateInputs, SaveVirtualSensor, DeleteVirtualSensor,
  ResetVirtualSensors, RestoreVirtualSensors, SetTargets, SetRtcConfig, SetDisplayConfig,
  SetManualTime, SetScheduleTimezone, ResetClimateTargets, SetDashboardLayout,
  ResetDashboardLayout, SetHistoryRetention, SetMqttConfig, SetMqttInputs, RestoreMqttInputs,
  SetOtaHostname, RestoreSetting, SetFanAuto, SetFanPolicy, SensorProfile,
};

struct CommandSpec {
  const char* name;
  Command kind;
  Role minimum;
  bool mqtt;
};

// Both paired authorization and standard command routing use this inventory.
inline const CommandSpec* commandSpec(const char* command) {
  if (!command) return nullptr;
  static const CommandSpec commands[] = {
      {"set_rest_mode", Command::SetRestMode, Role::Operator, true},
      {"stop_all", Command::StopAll, Role::Operator, true},
      {"set_device", Command::SetDevice, Role::Operator, true},
      {"run_device", Command::RunDevice, Role::Operator, true},
      {"stop_device", Command::StopDevice, Role::Operator, true},
      {"set_fan_manual", Command::SetFanManual, Role::Operator, true},
      {"apply_actions", Command::ApplyActions, Role::Operator, false},
      {"test_output", Command::TestOutput, Role::Administrator, false},
      {"configure_equipment", Command::ConfigureEquipment, Role::Administrator, false},
      {"reset_equipment", Command::ResetEquipment, Role::Administrator, false},
      {"restore_equipment", Command::RestoreEquipment, Role::Administrator, false},
      {"profile_phase", Command::ProfilePhase, Role::Administrator, false},
      {"repair_pump_budget", Command::RepairPumpBudget, Role::Administrator, false},
      {"repair_fan_policy", Command::RepairFanPolicy, Role::Administrator, false},
      {"usage_meter", Command::UsageMeter, Role::Administrator, false},
      {"confirm_sensor_replacement", Command::ConfirmSensorReplacement, Role::Administrator, false},
      {"sensor_profile", Command::SensorProfile, Role::Administrator, false},
      {"set_sensor_offset", Command::SetSensorOffset, Role::Administrator, false},
      {"reset_sensor_offsets", Command::ResetSensorOffsets, Role::Administrator, false},
      {"set_climate_inputs", Command::SetClimateInputs, Role::Administrator, false},
      {"save_virtual_sensor", Command::SaveVirtualSensor, Role::Administrator, false},
      {"delete_virtual_sensor", Command::DeleteVirtualSensor, Role::Administrator, false},
      {"reset_virtual_sensors", Command::ResetVirtualSensors, Role::Administrator, false},
      {"restore_virtual_sensors", Command::RestoreVirtualSensors, Role::Administrator, false},
      {"set_targets", Command::SetTargets, Role::Administrator, true},
      {"set_rtc_config", Command::SetRtcConfig, Role::Administrator, true},
      {"set_display_config", Command::SetDisplayConfig, Role::Administrator, true},
      {"set_manual_time", Command::SetManualTime, Role::Administrator, false},
      {"set_schedule_timezone", Command::SetScheduleTimezone, Role::Administrator, false},
      {"reset_climate_targets", Command::ResetClimateTargets, Role::Administrator, false},
      {"set_dashboard_layout", Command::SetDashboardLayout, Role::Administrator, false},
      {"reset_dashboard_layout", Command::ResetDashboardLayout, Role::Administrator, false},
      {"set_history_retention", Command::SetHistoryRetention, Role::Administrator, false},
      {"set_mqtt_config", Command::SetMqttConfig, Role::Administrator, false},
      {"set_mqtt_inputs", Command::SetMqttInputs, Role::Administrator, false},
      {"restore_mqtt_inputs", Command::RestoreMqttInputs, Role::Administrator, false},
      {"set_ota_hostname", Command::SetOtaHostname, Role::Administrator, false},
      {"restore_setting", Command::RestoreSetting, Role::Administrator, false},
      {"set_fan_auto", Command::SetFanAuto, Role::None, false},
      {"set_fan_policy", Command::SetFanPolicy, Role::None, false},
  };
  for (const auto& entry : commands) {
    if (!strcmp(command, entry.name)) return &entry;
  }
  return nullptr;
}

inline bool mayCommand(Role role, const char* command, bool mqtt) {
  if (role != Role::Operator && role != Role::Administrator) return false;
  const auto* entry = commandSpec(command);
  return entry && entry->minimum != Role::None && role >= entry->minimum && (!mqtt || entry->mqtt);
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
        "/api/v1/profiles/catalog", "/api/v1/history/system",
    };
    for (const char* read : reads) if (!strcmp(path, read)) return true;
  } else if (!strcmp(path, "/api/v1/control")) {
    return role >= Role::Operator;
  }
  return role == Role::Administrator;
}
}  // namespace founderAccess
