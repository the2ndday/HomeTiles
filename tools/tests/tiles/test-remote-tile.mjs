import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
const read = (rel) => fs.readFileSync(path.join(root, rel), 'utf8');

// 1. Stable ID, policy, registry, sidecar, entity declaration, bundle.
const tileType = read('src/types/tile_type.h');
assert.match(tileType, /TILE_TIMER = 30,\n(?:\s*\/\/.*\n)*\s*TILE_REMOTE = 31\n\};/, 'TILE_REMOTE appended as 31');

const policy = read('src/types/tile_type_policy.h');
assert.match(policy, /tileTypeAllowedInScreensaver\(int type\) \{[^}]*TILE_REMOTE/);
assert.match(policy, /tileTypeHasFixedIconColorOnly\(int type\) \{[^}]*TILE_REMOTE/);

const registry = read('src/types/types_registry.cpp');
assert.match(registry, /TILE_REMOTE,\s*"Fernbedienung",\s*"remote_tile",\s*"remote",\s*"remote"/);
assert.match(registry, /case TILE_REMOTE: return i18n::remote_label\(language, i18n::RemoteLabel::Type\);/);

const tileConfig = read('src/tiles/config/tile_config.h');
assert.match(tileConfig, /tileKeepsFlowEntities\(int type\) \{[^}]*TILE_REMOTE/);
assert.match(tileConfig, /if \(tile\.type == TILE_REMOTE\)/);

const entitySearch = read('src/network/bridge/entity_search.cpp');
assert.match(entitySearch, /void addRemoteEntries\(/);
assert.match(entitySearch, /else if \(slots\[i\]\.type == TILE_REMOTE\) addRemoteEntries/);

const bundle = JSON.parse(read('src/web/admin/bundle.json'));
assert.ok(bundle.sources.includes('src/types/remote/admin.js'), 'remote admin.js bundled');

// 2. i18n: RemoteLabel defined with 18 entries and present in all 9 locales.
const i18nH = read('src/core/i18n/i18n.h');
assert.match(i18nH, /static_assert\(static_cast<int>\(RemoteLabel::Count\) == 18/);
const i18nCpp = read('src/core/i18n/i18n.cpp');
assert.match(i18nCpp, /const char\* remote_label\(const char\* language_code, RemoteLabel label\)/);
const localeBlocks = i18nCpp.match(/static const LocaleProfile kLocale[A-Za-z]+ = \{/g) || [];
assert.equal(localeBlocks.length, 9, 'all 9 locales exist');
for (const label of ['"Fernbedienung"', '"Remote"', '"Télécommande"', '"Pilot"', '"Ovladač"', '"Mando"', '"Ovládač"', '"Пульт"', '"Telecomando"']) {
  assert.ok(i18nCpp.includes(label), `missing localized remote type label ${label}`);
}

// 3. Exercise the real browser JS (src/types/remote/admin.js).
const elements = new Map();
function makeEl(tag = 'div') {
  const el = {
    tagName: tag.toUpperCase(),
    className: '',
    value: '',
    innerHTML: '',
    children: [],
    appendChild(child) {
      this.children.push(child);
      return child;
    },
  };
  return el;
}

const savedForm = new Map();
const sandbox = {
  document: {
    getElementById: (id) => elements.get(id) || null,
    createElement: (tag) => makeEl(tag),
  },
  escapeHtml: (s) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;'),
  iconGlyphHtml: (name) => `<i class="mdi mdi-${name}"></i>`,
  loadIconColorFields: () => {},
  saveIconColorFields: () => {},
  resetIconColorFields: () => {},
};
vm.createContext(sandbox);
vm.runInContext(read('src/types/remote/admin.js'), sandbox);

// Populate inputs for tab 't5'.
for (let i = 0; i < 13; i++) {
  elements.set('t5_remote_slot_' + i, makeEl('select'));
  elements.set('t5_remote_icon_' + i, makeEl('input'));
}

// Round-trip load -> save -> reset (keyed format, immune to leading-newline trimming).
const sampleRecord = '1:script.tv_nav_up\n3:script.tv_nav_left\n4:script.tv_nav_select\n5:script.tv_nav_right\n6:script.tv_back\tarrow-left\n7:script.tv_nav_down\n8:script.tv_nav_settings\tcog';
sandbox.loadRemoteFields('t5', { flow_entities: sampleRecord });
assert.equal(elements.get('t5_remote_slot_1').value, 'script.tv_nav_up');
assert.equal(elements.get('t5_remote_slot_4').value, 'script.tv_nav_select');
assert.equal(elements.get('t5_remote_slot_8').value, 'script.tv_nav_settings');
assert.equal(elements.get('t5_remote_icon_8').value, 'cog');

const fd = { append: (k, v) => savedForm.set(k, v) };
sandbox.saveRemoteFields('t5', fd);
assert.equal(savedForm.get('flow_entities'), sampleRecord);

// Preview preserves existing children (.tile-icon, .tile-resize-handle) and
// appends the 3x3 = 9-cell .remote-pad-grid.
const tileEl = makeEl('div');
const iconStub = makeEl('span');
iconStub.className = 'tile-icon';
const handleStub = makeEl('div');
handleStub.className = 'tile-resize-handle';
tileEl.appendChild(iconStub);
tileEl.appendChild(handleStub);
sandbox.applyRemotePreview(tileEl, { flow_entities: sampleRecord });
assert.equal(tileEl.children.length, 3);
assert.equal(tileEl.children[0], iconStub);
assert.equal(tileEl.children[1], handleStub);
const grid = tileEl.children[2];
assert.equal(grid.className, 'remote-pad-grid');
assert.equal(grid.children.length, 1);
const dpadSlot = grid.children[0];
assert.equal(dpadSlot.className, 'remote-dpad-slot');
assert.equal(dpadSlot.children.length, 1);
const dpad = dpadSlot.children[0];
assert.equal(dpad.className, 'remote-dpad-area');
assert.equal(dpad.children.length, 9);
assert.match(dpad.children[0].className, /remote-pad-empty/);
assert.match(dpad.children[2].className, /remote-pad-empty/);
assert.match(dpad.children[1].className, /remote-pad-btn remote-pad-cross remote-pos-up is-configured/);
assert.match(dpad.children[1].innerHTML, /mdi-chevron-up/);
assert.match(dpad.children[4].innerHTML, /mdi-circle-outline/);
assert.match(dpad.children[8].className, /remote-pad-btn remote-pad-corner is-configured/);
assert.match(dpad.children[8].innerHTML, /mdi-cog/);

// When any volume slot (9, 10, 11) is configured, preview adds .remote-vol-row below .remote-dpad-area.
// When mute state entity (slot 12) is "on", Mute button gets .is-active.
const volRecord = sampleRecord + '\n9:script.tv_volume_down\n10:script.tv_mute_toggle\n11:script.tv_volume_up\n12:switch.pc_speaker_mute';
const volTileEl = makeEl('div');
sandbox.applyRemotePreview(volTileEl, { flow_entities: volRecord }, { values: { 'switch.pc_speaker_mute': 'on' } });
const volGrid = volTileEl.children[0];
assert.equal(volGrid.className, 'remote-pad-grid remote-has-volume');
assert.equal(volGrid.children.length, 2);
const volRow = volGrid.children[1];
assert.equal(volRow.className, 'remote-vol-row');
assert.equal(volRow.children.length, 3);
assert.match(volRow.children[0].className, /remote-pad-btn remote-pad-vol is-configured/);
assert.match(volRow.children[0].innerHTML, /mdi-minus/);
assert.match(volRow.children[1].className, /is-active/);
assert.match(volRow.children[1].innerHTML, /mdi-volume-off/);
assert.match(volRow.children[2].innerHTML, /mdi-plus/);

// Reset clears every slot and icon input.
sandbox.resetRemoteFields('t5');
assert.equal(sandbox.remoteRecordFromInputs('t5'), '');

// 4. Host C++ test of remote_entries.h if g++ is available.
try {
  execFileSync('g++', ['--version'], { stdio: 'ignore' });
  const tmpBin = '/tmp/test-remote-entries';
  const cppSrc = `
#include <cassert>
#include <string>
#include "src/types/remote/remote_entries.h"
int main() {
  using namespace remote_entries;
  assert(normalize("") == "");
  assert(normalize("\\n\\n\\n") == "");
  const std::string rec = "1:script.tv_nav_up\\n3:script.tv_nav_left\\n4:script.tv_nav_select\\n5:script.tv_nav_right\\n7:script.tv_nav_down\\n8:script.tv_nav_settings\\tMDI:Cog\\n9:script.tv_volume_down\\n10:script.tv_mute_toggle\\n11:script.tv_volume_up";
  const std::string norm = normalize(rec.c_str());
  assert(norm[0] == '1');
  auto parsed = parse(norm.c_str());
  assert(parsed[kTopLeft].target.empty());
  assert(parsed[kUp].target == "script.tv_nav_up");
  assert(parsed[kSelect].target == "script.tv_nav_select");
  assert(parsed[kBottomRight].target == "script.tv_nav_settings");
  assert(parsed[kBottomRight].icon == "cog");
  assert(has_volume_row(parsed));
  assert(parsed[kVolDown].target == "script.tv_volume_down");
  assert(parsed[kVolMute].target == "script.tv_mute_toggle");
  assert(parsed[kVolUp].target == "script.tv_volume_up");
  assert(is_muted_payload("on") && is_muted_payload("muted") && is_muted_payload("{\\"is_volume_muted\\":true}"));
  assert(!is_muted_payload("off") && !is_muted_payload(""));
  assert(is_cross(kUp) && is_cross(kDown) && is_cross(kLeft) && is_cross(kRight) && is_cross(kSelect));
  assert(!is_cross(kTopLeft) && !is_cross(kTopRight) && !is_cross(kBottomLeft) && !is_cross(kBottomRight));
  return 0;
}
`;
  execFileSync('g++', ['-std=c++17', '-x', 'c++', '-', '-I', root, '-o', tmpBin], { input: cppSrc, stdio: ['pipe', 'inherit', 'inherit'] });
  execFileSync(tmpBin, { stdio: 'inherit' });
  fs.unlinkSync(tmpBin);
} catch (err) {
  if (err && err.code === 'ENOENT') {
    console.log('SKIP: g++ not available for remote_entries.h host test');
  } else {
    throw err;
  }
}

console.log('PASS: remote/dpad tile contract');
