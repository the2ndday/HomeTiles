#include "src/types/remote/web_handler.h"

#include "src/types/remote/remote_entries.h"

void apply_remote_fields_from_request(WebServer& server, Tile& tile) {
  if (server.hasArg("flow_entities")) {
    tile.flow_entities = remote_entries::normalize(server.arg("flow_entities").c_str()).c_str();
  } else {
    std::array<remote_entries::Entry, remote_entries::kSlotCount> entries =
        remote_entries::parse(tile.flow_entities.c_str());
    bool any_slot_arg = false;
    for (size_t i = 0; i < remote_entries::kSlotCount; ++i) {
      String slot_key = "remote_slot_" + String(i);
      String icon_key = "remote_icon_" + String(i);
      if (server.hasArg(slot_key)) {
        entries[i].target = server.arg(slot_key).c_str();
        any_slot_arg = true;
      }
      if (server.hasArg(icon_key)) {
        entries[i].icon = server.arg(icon_key).c_str();
        any_slot_arg = true;
      }
    }
    if (any_slot_arg) {
      tile.flow_entities = remote_entries::serialize(entries).c_str();
    } else {
      tile.flow_entities = remote_entries::normalize(tile.flow_entities.c_str()).c_str();
    }
  }
  tile.sensor_decimals = 0xFF;
  tile.sensor_value_font = 0;
  tile.sensor_display_mode = 0;
  tile.sensor_gauge_min = 0;
  tile.sensor_gauge_max = 100;
}
