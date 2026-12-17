  // Remote / D-Pad tile (TILE_REMOTE = 31): 13-entry record (3x3 D-pad + corners,
  // optional 4th volume row: 9=Vol-, 10=Mute, 11=Vol+, plus optional 12=Mute state
  // entity) stored in Tile::flow_entities as keyed lines (`<slot>:<target>[\t<icon>]`).
  const REMOTE_SLOT_COUNT = 13;
  const REMOTE_BUTTON_COUNT = 12;
  const REMOTE_CROSS_SLOTS = new Set([1, 3, 4, 5, 7]);
  const REMOTE_VOLUME_SLOTS = new Set([9, 10, 11]);
  const REMOTE_DEFAULT_ICONS = Object.freeze({
    1: 'chevron-up',
    3: 'chevron-left',
    4: 'circle-outline',
    5: 'chevron-right',
    6: 'arrow-left',
    7: 'chevron-down',
    8: 'home',
    9: 'minus',
    10: 'volume-off',
    11: 'plus'
  });

  function parseRemoteEntries(record) {
    const out = Array.from({ length: REMOTE_SLOT_COUNT }, () => ({ target: '', icon: '' }));
    if (!record) return out;
    const lines = String(record).split('\n');
    let positional = 0;
    for (const raw of lines) {
      let slot = positional;
      let body = raw;
      const keyed = /^([0-9]|1[0-2]):(.*)$/.exec(raw);
      if (keyed) {
        slot = Number(keyed[1]);
        body = keyed[2];
      } else {
        positional++;
      }
      if (slot < 0 || slot >= REMOTE_SLOT_COUNT) continue;
      const tabIdx = body.indexOf('\t');
      const target = (tabIdx >= 0 ? body.slice(0, tabIdx) : body).trim();
      let icon = (tabIdx >= 0 ? body.slice(tabIdx + 1) : '').trim().toLowerCase();
      if (icon.startsWith('mdi:')) icon = icon.slice(4);
      icon = icon.replace(/[^a-z0-9_-]/g, '');
      out[slot] = { target, icon };
    }
    return out;
  }

  function serializeRemoteEntries(entries) {
    const lines = [];
    for (let i = 0; i < REMOTE_SLOT_COUNT; i++) {
      const e = entries[i] || {};
      const target = String(e.target || '').replace(/[\r\n\t]/g, '').trim();
      let icon = String(e.icon || '').trim().toLowerCase();
      if (icon.startsWith('mdi:')) icon = icon.slice(4);
      icon = icon.replace(/[^a-z0-9_-]/g, '');
      if (!target && !icon) continue;
      lines.push(i + ':' + (icon ? (target + '\t' + icon) : target));
    }
    return lines.join('\n');
  }

  function remoteRecordFromInputs(tab) {
    const entries = [];
    for (let i = 0; i < REMOTE_SLOT_COUNT; i++) {
      const target = document.getElementById(tab + '_remote_slot_' + i)?.value || '';
      const icon = document.getElementById(tab + '_remote_icon_' + i)?.value || '';
      entries.push({ target, icon });
    }
    return serializeRemoteEntries(entries);
  }

  function loadRemoteFields(tab, data) {
    loadIconColorFields(tab, data);
    const entries = parseRemoteEntries(data?.flow_entities || '');
    for (let i = 0; i < REMOTE_SLOT_COUNT; i++) {
      const sel = document.getElementById(tab + '_remote_slot_' + i);
      if (sel) sel.value = entries[i].target || '';
      const iconInput = document.getElementById(tab + '_remote_icon_' + i);
      if (iconInput) iconInput.value = entries[i].icon || '';
    }
  }

  function saveRemoteFields(tab, formData) {
    formData.append('flow_entities', remoteRecordFromInputs(tab));
    saveIconColorFields(tab, formData);
  }

  function resetRemoteFields(tab) {
    for (let i = 0; i < REMOTE_SLOT_COUNT; i++) {
      const sel = document.getElementById(tab + '_remote_slot_' + i);
      if (sel) sel.value = '';
      const iconInput = document.getElementById(tab + '_remote_icon_' + i);
      if (iconInput) iconInput.value = '';
    }
    resetIconColorFields(tab);
  }

  function remotePreviewGlyphHtml(iconName) {
    if (typeof iconGlyphHtml === 'function') {
      const html = iconGlyphHtml(iconName);
      if (html) return html;
    }
    const clean = String(iconName || '').replace(/^mdi:/i, '');
    return clean ? ('<span class="mdi mdi-' + escapeHtml(clean) + '"></span>') : '';
  }

  function isRemoteMutedState(raw) {
    if (raw === null || raw === undefined) return false;
    const s = String(raw).trim().toLowerCase();
    if (s === 'on' || s === 'true' || s === '1' || s === 'muted') return true;
    return s.includes('"is_volume_muted":true') || s.includes('"is_volume_muted": true') ||
           s.includes('"state":"on"') || s.includes('"state": "on"') ||
           s.includes('"state":"muted"') || s.includes('"state": "muted"');
  }

  function applyRemotePreview(tileEl, tile, sensorMeta) {
    if (!tileEl) return;
    const entries = parseRemoteEntries(tile?.flow_entities || '');
    const hasVolume = Boolean(entries[9]?.target || entries[10]?.target || entries[11]?.target);
    const limit = hasVolume ? REMOTE_BUTTON_COUNT : 9;
    const muteEntity = entries[12]?.target || '';
    const muteRaw = muteEntity
      ? (sensorMeta?.values?.[muteEntity] ?? sensorMeta?.switchStates?.[muteEntity] ?? '')
      : '';
    const muteActive = Boolean(muteEntity) && isRemoteMutedState(muteRaw);
    const CROSS_POS_CLASS = {
      1: 'remote-pos-up',
      3: 'remote-pos-left',
      4: 'remote-pos-select',
      5: 'remote-pos-right',
      7: 'remote-pos-down'
    };
    const root = document.createElement('div');
    root.className = 'remote-pad-grid' + (hasVolume ? ' remote-has-volume' : '');
    const dpadSlot = document.createElement('div');
    dpadSlot.className = 'remote-dpad-slot';
    const dpad = document.createElement('div');
    dpad.className = 'remote-dpad-area';
    for (let i = 0; i < 9; i++) {
      const entry = entries[i];
      const cross = REMOTE_CROSS_SLOTS.has(i);
      const hasTarget = Boolean(entry.target);
      const cell = document.createElement('div');
      if (!cross && !hasTarget) {
        cell.className = 'remote-pad-cell remote-pad-empty';
        dpad.appendChild(cell);
        continue;
      }
      const kindClass = cross ? ('remote-pad-cross ' + (CROSS_POS_CLASS[i] || '')) : 'remote-pad-corner';
      cell.className = 'remote-pad-cell remote-pad-btn ' + kindClass +
        (hasTarget ? ' is-configured' : ' is-unconfigured');
      const iconName = entry.icon || REMOTE_DEFAULT_ICONS[i] || 'gesture-tap-button';
      cell.innerHTML = remotePreviewGlyphHtml(iconName);
      dpad.appendChild(cell);
    }
    dpadSlot.appendChild(dpad);
    root.appendChild(dpadSlot);
    if (hasVolume) {
      const volRow = document.createElement('div');
      volRow.className = 'remote-vol-row';
      for (let i = 9; i < REMOTE_BUTTON_COUNT; i++) {
        const entry = entries[i];
        const hasTarget = Boolean(entry.target);
        const cell = document.createElement('div');
        if (!hasTarget) {
          cell.className = 'remote-pad-cell remote-pad-empty';
          volRow.appendChild(cell);
          continue;
        }
        const activeClass = (i === 10 && muteActive) ? ' is-active' : '';
        cell.className = 'remote-pad-cell remote-pad-btn remote-pad-vol is-configured' + activeClass;
        const iconName = entry.icon || REMOTE_DEFAULT_ICONS[i] || 'gesture-tap-button';
        cell.innerHTML = remotePreviewGlyphHtml(iconName);
        volRow.appendChild(cell);
      }
      root.appendChild(volRow);
    }
    if (typeof tileEl.querySelector === 'function') {
      const prev = tileEl.querySelector(':scope > .remote-pad-grid');
      if (prev && typeof prev.remove === 'function') prev.remove();
    }
    // Preserve existing children (.tile-icon for tonal engine, .tile-resize-handle
    // for drag-resize); hide standard tile text/icon via CSS.
    tileEl.appendChild(root);
  }
