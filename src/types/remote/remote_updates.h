#pragma once

// Loop service for Remote / D-Pad tiles with a Mute state entity (slot 12).
// Called from tiles_update_sensor_by_entity (tab_tiles_unified.cpp) and
// process_tile_update_queues (tile_update_service.h).
bool remote_entity_changed(const char* entity_id);
void process_remote_updates();
