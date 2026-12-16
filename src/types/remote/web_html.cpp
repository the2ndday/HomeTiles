#include "src/types/remote/web_html.h"

#include "src/core/config/config_manager.h"
#include "src/core/i18n/i18n.h"
#include "src/web/server/web_admin_utils.h"

namespace {

void append_slot_icon_input(String& html, const String& tab_id, size_t slot, const char* placeholder) {
  html += R"html(                <div class="remote-icon-row">
                  <input type="text" id=")html";
  html += tab_id;
  html += "_remote_icon_";
  html += String(slot);
  html += R"html(" class="remote-icon-input" maxlength="48" placeholder=")html";
  appendHtmlEscaped(html, placeholder);
  html += R"html(">
                </div>
)html";
}

}  // namespace

void append_remote_fields_html(String& html, const String& tab_id) {
  using i18n::RemoteLabel;
  const char* language = configManager.getConfig().language;
  html += R"html(
            <!-- Remote / D-Pad Fields -->
            <div id=")html";
  html += tab_id;
  html += R"html(_remote_fields" class="type-fields" data-auto-title=")html";
  appendHtmlEscaped(html, i18n::remote_label(language, RemoteLabel::Type));
  html += R"html(" data-auto-icon="remote">
              <div class="tile-place" data-tile-place="top">
                <div class="remote-section-label">)html";
  appendHtmlEscaped(html, i18n::remote_label(language, RemoteLabel::DpadSection));
  html += "</div>\n";

  const struct {
    size_t slot;
    RemoteLabel label;
  } cross_slots[] = {
      {1, RemoteLabel::Up},
      {7, RemoteLabel::Down},
      {3, RemoteLabel::Left},
      {5, RemoteLabel::Right},
      {4, RemoteLabel::Select},
  };
  for (const auto& item : cross_slots) {
    String field = "remote_slot_" + String(item.slot);
    html += "                ";
    appendEntityPickerField(html, tab_id, field.c_str(), i18n::remote_label(language, item.label), "scenes");
    html += "\n";
  }

  html += R"html(                <div class="remote-section-label">)html";
  appendHtmlEscaped(html, i18n::remote_label(language, RemoteLabel::CornersSection));
  html += "</div>\n";

  const struct {
    size_t slot;
    RemoteLabel label;
    const char* default_icon;
  } corner_slots[] = {
      {0, RemoteLabel::TopLeft, ""},
      {2, RemoteLabel::TopRight, ""},
      {6, RemoteLabel::BottomLeft, "arrow-left"},
      {8, RemoteLabel::BottomRight, "home"},
  };
  const char* icon_placeholder = i18n::remote_label(language, RemoteLabel::IconPlaceholder);
  for (const auto& item : corner_slots) {
    String field = "remote_slot_" + String(item.slot);
    html += "                ";
    appendEntityPickerField(html, tab_id, field.c_str(), i18n::remote_label(language, item.label), "scenes");
    html += "\n";
    append_slot_icon_input(html, tab_id, item.slot,
                           item.default_icon[0] ? item.default_icon : icon_placeholder);
  }

  html += R"html(                <div class="remote-section-label">)html";
  appendHtmlEscaped(html, i18n::remote_label(language, RemoteLabel::VolumeSection));
  html += "</div>\n";

  const struct {
    size_t slot;
    RemoteLabel label;
  } volume_slots[] = {
      {9, RemoteLabel::VolDown},
      {10, RemoteLabel::VolMute},
      {11, RemoteLabel::VolUp},
  };
  for (const auto& item : volume_slots) {
    String field = "remote_slot_" + String(item.slot);
    html += "                ";
    appendEntityPickerField(html, tab_id, field.c_str(), i18n::remote_label(language, item.label), "scenes");
    html += "\n";
  }
  html += "                ";
  appendEntityPickerField(html, tab_id, "remote_slot_12",
                          i18n::remote_label(language, RemoteLabel::MuteState), "switches");
  html += "\n";

  html += R"html(              </div>
            </div>
)html";
}
