#include "src/types/remote/web_scripts.h"

#include "src/core/config/config_manager.h"
#include "src/core/i18n/i18n.h"

namespace {

void append_remote_js_string(String& html, const char* value) {
  html += "'";
  for (const char* c = value ? value : ""; *c; ++c) {
    switch (*c) {
      case '\\': html += "\\\\"; break;
      case '\'': html += "\\'"; break;
      case '\r': break;
      case '\n': html += "\\n"; break;
      case '<': html += "\\x3c"; break;
      default: html += *c; break;
    }
  }
  html += "'";
}

}  // namespace

void append_remote_scripts(String& html) {
  using i18n::RemoteLabel;
  const char* language = configManager.getConfig().language;
  html += "\n  <script>\n  const REMOTE_I18N = Object.freeze({\n";
  html += "    type: ";
  append_remote_js_string(html, i18n::remote_label(language, RemoteLabel::Type));
  html += "\n  });\n  </script>\n";
}
