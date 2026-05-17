# WeGame Shell MVP Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Turn the current NovaGameBox demo into a visible WeGame-style launcher shell with update, login, store, library, download center, settings, iframe content, and native bridge fallbacks.

**Architecture:** Keep the existing C++ Win32/DX11/CEF host and enhance the `frontend/app` fallback UI that CEF loads reliably. Treat native services as command providers through `native_bridge.js`, with graceful demo responses when the C++ side is unavailable in browser preview.

**Tech Stack:** Plain HTML/CSS/JavaScript in `frontend/app`, Node built-in test runner for static contract checks, existing C++ NativeBridge commands.

---

### Task 1: Frontend Contract Tests

**Files:**
- Create: `frontend/tests/app-shell-contract.test.mjs`
- Modify: `frontend/package.json`

- [ ] Write tests that assert the shell exposes update/login/home screens, sidebar sections, content iframe, reference browser, download panel, and settings panel.
- [ ] Add `npm test` script using `node --test`.
- [ ] Run `npm test` and confirm it fails before UI changes because required elements are missing.

### Task 2: Shell Markup And Layout

**Files:**
- Modify: `frontend/app/index.html`
- Modify: `frontend/app/styles.css`

- [ ] Replace the current narrow home shell with a richer WeGame-style app frame.
- [ ] Add top navigation, left game rail, center iframe workspace, right activity panel, bottom download dock, library overlay, settings overlay, and reference browser.
- [ ] Preserve existing update and login screens and native window controls.

### Task 3: Shell Interactions

**Files:**
- Modify: `frontend/app/app.js`
- Modify: `frontend/app/native_bridge.js` if browser fallback is missing
- Modify: `frontend/app/game_catalog.js`

- [ ] Add navigation between Store, Library, Community, Downloads, and Settings.
- [ ] Render local/demo game data from catalog and scanned native results.
- [ ] Wire download actions to `download.start/list`, game launch to `game.launch`, and window controls to native commands.
- [ ] Keep iframe link isolation through `postMessage` and the reference browser.

### Task 4: Verify

**Files:**
- No production edits unless verification exposes a defect.

- [ ] Run `npm test` in `frontend`.
- [ ] Run `npm run build` in `frontend`.
- [ ] Report any remaining native-side gaps honestly, especially real download, game scan, login account, update, and persistence.
