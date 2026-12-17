#include "src/types/remote/renderer.h"

#include <Arduino.h>

#include "src/devices/device.h"
#include "src/network/bridge/ha_bridge_config.h"
#include "src/tiles/config/tile_icon_colors.h"
#include "src/tiles/icons/mdi_icons.h"
#include "src/tiles/runtime/tile_icon_disc.h"
#include "src/tiles/runtime/tile_icon_source.h"
#include "src/tiles/runtime/tile_renderer_fonts.h"
#include "src/tiles/runtime/tile_renderer_shared.h"
#include "src/types/climate/layout.h"
#include "src/types/remote/remote_entries.h"
#include "src/types/remote/remote_updates.h"
#include "src/ui/shared/tone_color.h"
#include "src/ui/shared/ui_surface_style.h"
#include "src/ui/shared/ui_theme.h"

namespace {

constexpr uint32_t kMuteActiveColor = 0xFFC107;
constexpr size_t kMaxMuteViews = 16;

struct RemoteBtnEventData {
  String target;
  scene_publish_cb_t callback;
};

struct RemoteMuteView {
  lv_obj_t* card = nullptr;
  lv_obj_t* mute_btn = nullptr;
  lv_obj_t* mute_lbl = nullptr;
  String state_entity;
  uint32_t rest_bg = 0;
  uint32_t rest_pressed = 0;
  uint8_t rest_opa = LV_OPA_COVER;
  uint8_t press_opa = LV_OPA_COVER;
  uint32_t rest_icon = 0xFFFFFF;
  bool has_target = false;
  bool dirty = false;
};

RemoteMuteView* g_mute_views[kMaxMuteViews] = {};
bool g_any_mute_dirty = false;

void forget_mute_view(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_DELETE) return;
  RemoteMuteView* view = static_cast<RemoteMuteView*>(lv_event_get_user_data(e));
  for (RemoteMuteView*& slot : g_mute_views) {
    if (slot == view) slot = nullptr;
  }
  delete view;
}

void remember_mute_view(RemoteMuteView* view) {
  for (RemoteMuteView*& slot : g_mute_views) {
    if (slot) continue;
    slot = view;
    return;
  }
}

void apply_mute_view_state(RemoteMuteView* view) {
  if (!view || !view->card || !view->mute_btn) return;
  String payload;
  if (!tile_icon_source::cached_payload(view->state_entity, payload)) {
    payload = haBridgeConfig.findSensorInitialValue(view->state_entity);
  }
  const bool muted = remote_entries::is_muted_payload(payload.c_str());
  if (muted) {
    const uint32_t active_rgb = tone_color::readable_icon(kMuteActiveColor);
    const bool see_through = tile_icon_disc::see_through(view->card);
    const uint8_t glow_pct = ui_surface_style::icon_glow_percent();
    const tone_color::Fill active_rest = tile_icon_disc::tile_fill(
        view->card, tile_icon_disc::card_state_color(view->card, false), active_rgb, true, false,
        see_through, glow_pct);
    const tone_color::Fill active_press = tile_icon_disc::tile_fill(
        view->card, tile_icon_disc::card_state_color(view->card, true), active_rgb, true, true,
        see_through, glow_pct);
    const uint32_t bg = active_rest.control_color;
    const uint32_t pressed =
        active_press.raised_color != bg ? active_press.raised_color : tone_color::pressed_card(bg);
    lv_obj_set_style_bg_color(view->mute_btn, lv_color_hex(bg), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(view->mute_btn, lv_color_hex(bg), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(view->mute_btn, lv_color_hex(pressed), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_grad_color(view->mute_btn, lv_color_hex(pressed), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(view->mute_btn, active_rest.control_opa, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(view->mute_btn, active_press.control_opa, LV_PART_MAIN | LV_STATE_PRESSED);
    if (view->mute_lbl) {
      lv_obj_set_style_text_color(view->mute_lbl, lv_color_hex(active_rgb), 0);
    }
  } else {
    lv_obj_set_style_bg_color(view->mute_btn, lv_color_hex(view->rest_bg), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(view->mute_btn, lv_color_hex(view->rest_bg), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(view->mute_btn, lv_color_hex(view->rest_pressed), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_grad_color(view->mute_btn, lv_color_hex(view->rest_pressed), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(view->mute_btn, view->rest_opa, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(view->mute_btn, view->press_opa, LV_PART_MAIN | LV_STATE_PRESSED);
    if (view->mute_lbl) {
      lv_obj_set_style_text_color(view->mute_lbl, lv_color_hex(view->rest_icon), 0);
    }
  }
}

void remote_btn_clicked_cb(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  RemoteBtnEventData* data = static_cast<RemoteBtnEventData*>(lv_event_get_user_data(e));
  if (data && data->callback && data->target.length()) {
    Serial.printf("[Remote] Button activated: %s\n", data->target.c_str());
    data->callback(data->target.c_str());
  }
}

void remote_btn_delete_cb(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_DELETE) return;
  delete static_cast<RemoteBtnEventData*>(lv_event_get_user_data(e));
}

String resolve_slot_icon(size_t slot, const remote_entries::Entry& entry) {
  if (!entry.icon.empty()) {
    return String(entry.icon.c_str());
  }
  if (remote_entries::is_cross(slot) || remote_entries::is_volume(slot)) {
    return String(remote_entries::default_icon(slot));
  }
  if (!entry.target.empty()) {
    String entity = haBridgeConfig.findSceneEntity(String(entry.target.c_str()));
    if (!entity.length() && entry.target.find('.') != std::string::npos) {
      entity = String(entry.target.c_str());
    }
    if (entity.length()) {
      String from_ha = normalizeMdiIconName(haBridgeConfig.findEntityIcon(entity));
      if (from_ha.length()) return from_ha;
    }
  }
  const char* fallback = remote_entries::default_icon(slot);
  if (fallback && fallback[0]) return String(fallback);
  return String("gesture-tap-button");
}

}  // namespace

lv_obj_t* render_remote_tile(lv_obj_t* parent, int col, int row, const Tile& tile, uint8_t /*index*/,
                             scene_publish_cb_t scene_cb) {
  lv_obj_t* card = lv_obj_create(parent);
  if (!card) return nullptr;

  const uint32_t card_color = tileBgColorOrDefault(tile, tileDefaultBgColor());
  ui_surface_style::apply_radius(card, tile_layout::scale_480(22), 0);
  lv_obj_set_style_border_width(card, 0, 0);
  lv_obj_set_style_shadow_width(card, 0, 0);
  lv_obj_set_style_pad_all(card, 0, 0);
  lv_obj_set_style_bg_color(card, lv_color_hex(card_color), 0);
  lv_obj_set_style_bg_grad_color(card, lv_color_hex(card_color), 0);
  lv_obj_set_style_bg_grad_dir(card, LV_GRAD_DIR_NONE, 0);
  lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
  lv_obj_remove_flag(card, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));

  place_tile_card(card, col, row, tile);
  lv_obj_update_layout(card);

  const lv_coord_t card_w = lv_obj_get_width(card);
  const lv_coord_t card_h = lv_obj_get_height(card);
  if (card_w <= 0 || card_h <= 0) return card;

  // Resolve optional fixed icon color so the 3x3 buttons match HomeTiles'
  // tonal control fill (dark, light, and filled cards).
  uint32_t own_color = 0;
  const bool has_own_color =
      tile.icon_colors.length() && tile_icon_colors::resolve(tile.icon_colors.c_str(), "", nullptr, own_color);
  const uint32_t active_icon_rgb =
      has_own_color ? tone_color::readable_icon(own_color) : ui_theme::icon();
  const uint32_t inactive_icon_rgb = ui_theme::icon_inactive();

  const uint32_t tone_rgb = has_own_color ? active_icon_rgb : ui_theme::icon();
  const bool tinted = has_own_color && tile_icon_disc::icon_color_tints(tone_rgb);
  const bool see_through = tile_icon_disc::see_through(card);
  const uint8_t glow_pct = ui_surface_style::icon_glow_percent();
  const tone_color::Fill rest_fill =
      tile_icon_disc::tile_fill(card, tile_icon_disc::card_state_color(card, false), tone_rgb, tinted, false,
                                see_through, glow_pct);
  const tone_color::Fill press_fill =
      tile_icon_disc::tile_fill(card, tile_icon_disc::card_state_color(card, true), tone_rgb, tinted, true,
                                see_through, glow_pct);
  const uint32_t btn_bg = rest_fill.control_color;
  const uint32_t btn_pressed =
      press_fill.raised_color != btn_bg ? press_fill.raised_color : tone_color::pressed_card(btn_bg);

  const auto entries = remote_entries::parse(tile.flow_entities.c_str());
  const bool show_volume = remote_entries::has_volume_row(entries);
  const int rows = show_volume ? 4 : 3;
  const size_t slot_limit = show_volume ? remote_entries::kButtonCount : 9;
  const String mute_state_entity(entries[remote_entries::kMuteState].target.c_str());

  const lv_coord_t pad = climate_layout::kOuterInset;
  const lv_coord_t gap = climate_layout::kGap;
  const lv_coord_t inner_w = card_w - pad * 2;
  const lv_coord_t inner_h = card_h - pad * 2;
  if (inner_w <= gap * 2 || inner_h <= gap * (rows - 1)) return card;

  // 3x3 D-pad area (top 3/4 when volume row is shown, full height otherwise).
  // Both cross bars share the same center thickness (`min(inner_w, dpad_h) / 3`)
  // while outer arms and corner cells fill the full tile width and D-pad height.
  const lv_coord_t vol_h = show_volume ? ((inner_h - gap) / 4) : 0;
  const lv_coord_t dpad_h = show_volume ? (inner_h - gap - vol_h) : inner_h;
  const lv_coord_t vol_y = pad + dpad_h + gap;
  const lv_coord_t dpad_arm = ((inner_w < dpad_h) ? inner_w : dpad_h) / 3;
  const lv_coord_t side_w = (inner_w - dpad_arm) / 2;
  const lv_coord_t side_h = (dpad_h - dpad_arm) / 2;

  const lv_coord_t dx[3] = {pad, pad + side_w, pad + inner_w - side_w};
  const lv_coord_t dw[3] = {side_w, inner_w - side_w * 2, side_w};
  const lv_coord_t dy[3] = {pad, pad + side_h, pad + dpad_h - side_h};
  const lv_coord_t dh[3] = {side_h, dpad_h - side_h * 2, side_h};

  lv_coord_t vx[3], vw[3];
  for (int i = 0; i < 3; ++i) {
    vx[i] = pad + ((inner_w + gap) * i) / 3;
    vw[i] = pad + ((inner_w + gap) * (i + 1)) / 3 - vx[i] - gap;
  }

  // Seamless connected D-pad cross backdrop (vertical + horizontal rounded bars).
  auto add_cross_bar = [&](lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h) {
    lv_obj_t* bar = lv_obj_create(card);
    if (!bar) return;
    lv_obj_set_pos(bar, x, y);
    lv_obj_set_size(bar, w, h);
    ui_surface_style::apply_radius(bar, climate_layout::kControlRadius, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_shadow_width(bar, 0, 0);
    lv_obj_set_style_pad_all(bar, 0, 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(btn_bg), 0);
    lv_obj_set_style_bg_grad_color(bar, lv_color_hex(btn_bg), 0);
    lv_obj_set_style_bg_grad_dir(bar, LV_GRAD_DIR_NONE, 0);
    lv_obj_set_style_bg_opa(bar, rest_fill.control_opa, 0);
    lv_obj_remove_flag(bar, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
  };
  add_cross_bar(dx[1], dy[0], dw[1], dpad_h);
  add_cross_bar(dx[0], dy[1], inner_w, dh[1]);

  for (size_t slot = 0; slot < slot_limit; ++slot) {
    const auto& entry = entries[slot];
    const bool cross = remote_entries::is_cross(slot);
    const bool vol = remote_entries::is_volume(slot);
    const bool has_target = !entry.target.empty();
    if (!cross && !has_target) continue;

    const int r = static_cast<int>(slot / 3);
    const int c = static_cast<int>(slot % 3);

    lv_obj_t* btn = lv_button_create(card);
    if (!btn) continue;
    if (vol) {
      lv_obj_set_pos(btn, vx[c], vol_y);
      lv_obj_set_size(btn, vw[c], vol_h);
    } else {
      lv_obj_set_pos(btn, dx[c], dy[r]);
      lv_obj_set_size(btn, dw[c], dh[r]);
    }
    // Keep button corners concentric with the outer card and identical to
    // Climate, Switch, Cover, and Timer inner controls.
    ui_surface_style::apply_radius(btn, slot == remote_entries::kSelect ? (climate_layout::kControlRadius / 2)
                                                                        : climate_layout::kControlRadius,
                                   0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(btn_bg), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(btn, lv_color_hex(btn_bg), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(btn, LV_GRAD_DIR_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn, lv_color_hex(btn_pressed), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_grad_color(btn, lv_color_hex(btn_pressed), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_grad_dir(btn, LV_GRAD_DIR_NONE, LV_PART_MAIN | LV_STATE_PRESSED);
    // Volume buttons carry their own resting control fill; the 5 D-pad cross
    // buttons sit transparently over the seamless cross backdrop and light up
    // on press; corner actions stay transparent at rest and light up on press.
    lv_obj_set_style_bg_opa(btn, vol ? rest_fill.control_opa : LV_OPA_TRANSP,
                            LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(btn, press_fill.control_opa, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_transform_width(btn, 0, LV_STATE_PRESSED);
    lv_obj_set_style_transform_height(btn, 0, LV_STATE_PRESSED);
    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
    disable_pressed_button_animation(btn);

    lv_obj_t* lbl = nullptr;
    if (FONT_MDI_ICONS) {
      const String icon_name = resolve_slot_icon(slot, entry);
      const String glyph = icon_name.length() ? getMdiChar(icon_name) : String();
      if (glyph.length()) {
        lbl = lv_label_create(btn);
        if (lbl) {
          set_label_style(lbl, lv_color_hex(has_target ? active_icon_rgb : inactive_icon_rgb), FONT_MDI_ICONS);
          lv_label_set_text(lbl, glyph.c_str());
          lv_obj_center(lbl);
        }
      }
    }

    if (slot == remote_entries::kVolMute && mute_state_entity.length()) {
      RemoteMuteView* view = new RemoteMuteView{};
      view->card = card;
      view->mute_btn = btn;
      view->mute_lbl = lbl;
      view->state_entity = mute_state_entity;
      view->rest_bg = btn_bg;
      view->rest_pressed = btn_pressed;
      view->rest_opa = rest_fill.control_opa;
      view->press_opa = press_fill.control_opa;
      view->rest_icon = has_target ? active_icon_rgb : inactive_icon_rgb;
      view->has_target = has_target;
      remember_mute_view(view);
      apply_mute_view_state(view);
      lv_obj_add_event_cb(card, forget_mute_view, LV_EVENT_DELETE, view);
    }

    if (has_target && scene_cb) {
      RemoteBtnEventData* data = new RemoteBtnEventData{String(entry.target.c_str()), scene_cb};
      lv_obj_add_event_cb(btn, remote_btn_clicked_cb, LV_EVENT_CLICKED, data);
      lv_obj_add_event_cb(btn, remote_btn_delete_cb, LV_EVENT_DELETE, data);
    } else {
      lv_obj_remove_flag(btn, LV_OBJ_FLAG_CLICKABLE);
    }
  }

  return card;
}

bool remote_entity_changed(const char* entity_id) {
  if (!entity_id || !*entity_id) return false;
  bool used = false;
  for (RemoteMuteView* view : g_mute_views) {
    if (view && view->state_entity.equalsIgnoreCase(entity_id)) {
      view->dirty = true;
      g_any_mute_dirty = true;
      used = true;
    }
  }
  return used;
}

void process_remote_updates() {
  if (!g_any_mute_dirty) return;
  g_any_mute_dirty = false;
  for (RemoteMuteView* view : g_mute_views) {
    if (view && view->dirty) {
      view->dirty = false;
      apply_mute_view_state(view);
    }
  }
}
