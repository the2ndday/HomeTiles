#pragma once

#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string>

// The 13 entries of a Remote / D-Pad tile (TILE_REMOTE), stored in
// Tile::flow_entities (/_tile_flow_entities) as keyed lines in row-major order:
//   0: Top-Left (corner)    1: Up (cross)       2: Top-Right (corner)
//   3: Left (cross)         4: Select (cross)   5: Right (cross)
//   6: Bottom-Left (corner) 7: Down (cross)     8: Bottom-Right (corner)
//   9: Volume Down         10: Mute            11: Volume Up  (optional 4th row)
//  12: Mute state entity (optional switch/binary_sensor for active mute highlight)
//
// Each non-empty slot is stored as `<slot>:<target>` or
// `<slot>:<target>\t<icon_name>`, so empty slots (including Top-Left) never
// produce leading blank lines that could be stripped by whitespace trimming.
namespace remote_entries {

static constexpr size_t kSlotCount = 13;
static constexpr size_t kButtonCount = 12;
static constexpr size_t kMaxTargetLen = 96;
static constexpr size_t kMaxIconLen = 48;

enum Slot : uint8_t {
  kTopLeft = 0,
  kUp = 1,
  kTopRight = 2,
  kLeft = 3,
  kSelect = 4,
  kRight = 5,
  kBottomLeft = 6,
  kDown = 7,
  kBottomRight = 8,
  kVolDown = 9,
  kVolMute = 10,
  kVolUp = 11,
  kMuteState = 12,
};

struct Entry {
  std::string target;
  std::string icon;
};

inline bool is_cross(size_t slot) {
  return slot == kUp || slot == kLeft || slot == kSelect || slot == kRight || slot == kDown;
}

inline bool is_volume(size_t slot) {
  return slot >= kVolDown && slot <= kVolUp;
}

inline bool has_volume_row(const std::array<Entry, kSlotCount>& entries) {
  return !entries[kVolDown].target.empty() || !entries[kVolMute].target.empty() ||
         !entries[kVolUp].target.empty();
}

inline const char* default_icon(size_t slot) {
  switch (slot) {
    case kUp: return "chevron-up";
    case kLeft: return "chevron-left";
    case kSelect: return "circle-outline";
    case kRight: return "chevron-right";
    case kDown: return "chevron-down";
    case kBottomLeft: return "arrow-left";
    case kBottomRight: return "home";
    case kVolDown: return "minus";
    case kVolMute: return "volume-off";
    case kVolUp: return "plus";
    default: return "";
  }
}

inline std::string trim_copy(const char* begin, const char* end) {
  while (begin < end && std::isspace(static_cast<unsigned char>(*begin))) ++begin;
  while (end > begin && std::isspace(static_cast<unsigned char>(*(end - 1)))) --end;
  return std::string(begin, end);
}

inline std::string clean_target(const std::string& raw) {
  std::string out;
  out.reserve(raw.size() > kMaxTargetLen ? kMaxTargetLen : raw.size());
  for (char c : raw) {
    if (c == '\r' || c == '\n' || c == '\t') continue;
    if (out.size() >= kMaxTargetLen) break;
    out += c;
  }
  return trim_copy(out.data(), out.data() + out.size());
}

inline std::string clean_icon(const std::string& raw) {
  std::string trimmed = trim_copy(raw.data(), raw.data() + raw.size());
  // Strip optional "mdi:" prefix (case-insensitive).
  if (trimmed.size() >= 4 &&
      (trimmed[0] == 'm' || trimmed[0] == 'M') &&
      (trimmed[1] == 'd' || trimmed[1] == 'D') &&
      (trimmed[2] == 'i' || trimmed[2] == 'I') &&
      trimmed[3] == ':') {
    trimmed.erase(0, 4);
  }
  std::string out;
  out.reserve(trimmed.size() > kMaxIconLen ? kMaxIconLen : trimmed.size());
  for (char c : trimmed) {
    unsigned char uc = static_cast<unsigned char>(c);
    if (std::isalnum(uc) || c == '-' || c == '_') {
      out += static_cast<char>(std::tolower(uc));
      if (out.size() >= kMaxIconLen) break;
    }
  }
  return out;
}

inline std::array<Entry, kSlotCount> parse(const char* record) {
  std::array<Entry, kSlotCount> out{};
  if (!record || !*record) return out;
  size_t positional_slot = 0;
  const char* p = record;
  while (*p) {
    const char* line_end = p;
    while (*line_end && *line_end != '\n') ++line_end;
    const char* body = p;
    size_t slot = positional_slot;
    if (line_end - p >= 2 && p[0] >= '0' && p[0] <= '9' && p[1] == ':') {
      slot = static_cast<size_t>(p[0] - '0');
      body = p + 2;
    } else if (line_end - p >= 3 && p[0] == '1' && (p[1] >= '0' && p[1] <= '2') && p[2] == ':') {
      slot = static_cast<size_t>(10 + (p[1] - '0'));
      body = p + 3;
    } else {
      ++positional_slot;
    }
    if (slot < kSlotCount) {
      const char* tab = body;
      while (tab < line_end && *tab != '\t') ++tab;
      out[slot].target = clean_target(trim_copy(body, tab));
      if (tab < line_end) {
        out[slot].icon = clean_icon(trim_copy(tab + 1, line_end));
      }
    }
    p = *line_end ? (line_end + 1) : line_end;
  }
  return out;
}

inline std::string serialize(const std::array<Entry, kSlotCount>& entries) {
  std::string out;
  for (size_t i = 0; i < kSlotCount; ++i) {
    const std::string target = clean_target(entries[i].target);
    const std::string icon = clean_icon(entries[i].icon);
    if (target.empty() && icon.empty()) continue;
    if (!out.empty()) out += '\n';
    out += std::to_string(i);
    out += ':';
    out += target;
    if (!icon.empty()) {
      out += '\t';
      out += icon;
    }
  }
  return out;
}

inline std::string normalize(const char* record) {
  return serialize(parse(record));
}

// Interpret a cached Home Assistant state payload (plain string or JSON with
// "state" / "is_volume_muted") as muted/active.
inline bool is_muted_payload(const char* raw) {
  if (!raw || !*raw) return false;
  std::string s(raw);
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  std::string trimmed = trim_copy(s.data(), s.data() + s.size());
  if (trimmed == "on" || trimmed == "true" || trimmed == "1" || trimmed == "muted") return true;
  if (trimmed.find("\"is_volume_muted\":true") != std::string::npos ||
      trimmed.find("\"is_volume_muted\": true") != std::string::npos) {
    return true;
  }
  if (trimmed.find("\"state\":\"on\"") != std::string::npos ||
      trimmed.find("\"state\": \"on\"") != std::string::npos ||
      trimmed.find("\"state\":\"muted\"") != std::string::npos ||
      trimmed.find("\"state\": \"muted\"") != std::string::npos) {
    return true;
  }
  return false;
}

}  // namespace remote_entries
