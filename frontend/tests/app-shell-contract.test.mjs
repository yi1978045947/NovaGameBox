import assert from "node:assert/strict";
import { existsSync, readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import test from "node:test";

const root = dirname(dirname(fileURLToPath(import.meta.url)));
const html = readFileSync(join(root, "app", "index.html"), "utf8");
const script = readFileSync(join(root, "app", "app.js"), "utf8");
const styles = readFileSync(join(root, "app", "styles.css"), "utf8");
const nativeBridge = readFileSync(join(root, "app", "native_bridge.js"), "utf8");
const gameCatalog = readFileSync(join(root, "app", "game_catalog.js"), "utf8");
const nativeRoot = dirname(root);
const nativeApp = readFileSync(join(nativeRoot, "src", "NovaGameBox", "app", "NovaGameBoxApp.cpp"), "utf8");
const gameService = readFileSync(join(nativeRoot, "src", "NovaGameBox", "game", "GameService.cpp"), "utf8");
const loginAdapter = readFileSync(join(nativeRoot, "src", "NovaGameBox", "login", "LoginSdkAdapter.cpp"), "utf8");
const mainWindow = readFileSync(join(nativeRoot, "src", "NovaGameBox", "window", "MainWindow.cpp"), "utf8");
const dxRenderHeader = readFileSync(join(nativeRoot, "src", "NovaGameBox", "render", "Dx11RenderContext.h"), "utf8");
const dxRenderImpl = readFileSync(join(nativeRoot, "src", "NovaGameBox", "render", "Dx11RenderContext.cpp"), "utf8");
const cefOsrHost = readFileSync(join(nativeRoot, "src", "NovaGameBox", "cef", "CefOsrHost.cpp"), "utf8");
const nativeProject = readFileSync(join(nativeRoot, "src", "NovaGameBox", "NovaGameBox.vcxproj"), "utf8");
const updaterProject = readFileSync(join(nativeRoot, "src", "NovaGameBoxUpdater", "NovaGameBoxUpdater.vcxproj"), "utf8");
const cefClientHeader = readFileSync(join(nativeRoot, "src", "NovaGameBox", "cef", "CefClientImpl.h"), "utf8");
const cefClientImpl = readFileSync(join(nativeRoot, "src", "NovaGameBox", "cef", "CefClientImpl.cpp"), "utf8");
const mxdHtml = readFileSync(join(root, "app", "pages", "mxd_ingame.html"), "utf8");
const mxdCss = readFileSync(join(root, "app", "pages", "mxd_ingame.css"), "utf8");
const mxdPage = readFileSync(join(root, "app", "pages", "mxd_page.js"), "utf8");
const mxdScript = readFileSync(join(root, "app", "pages", "mxd_news_data.js"), "utf8");
const gameManifest = JSON.parse(readFileSync(join(root, "app", "data", "games.json"), "utf8"));

test("launcher exposes the required application screens", () => {
  for (const view of ["update", "login", "home"]) {
    assert.match(html, new RegExp(`data-view="${view}"`));
  }
});

test("launcher keeps the update and login flow before entering home", () => {
  assert.match(html, /<main class="launcher" data-screen="update">/);
  assert.match(html, /screen screen-update is-active/);
  assert.doesNotMatch(html, /screen screen-home is-active/);

  const bootSection = script.slice(script.lastIndexOf("renderGameCatalog"));
  assert.match(bootSection, /runUpdateCheck\(\)/);
  assert.match(script, /showScreen\("login"\)/);
  assert.match(script, /onNativeLoginSuccess/);
});

test("home shell contains WeGame-style persistent regions", () => {
  for (const selector of [
    "home-taskbar",
    "store-rail",
    "store-workspace",
    "game-launch-workspace",
    "activity-panel",
    "download-center",
    "library-panel",
    "settings-panel",
    "reference-browser"
  ]) {
    assert.match(html, new RegExp(selector));
  }
});

test("home shell follows the WeGame-style chrome contract", () => {
  assert.match(html, /class="nav-history"/);
  assert.match(html, /class="window-button window-maximize"/);
  assert.doesNotMatch(html, /home-bottom-dock/);
  assert.doesNotMatch(html, /download-pill/);

  assert.match(styles, /\.home-taskbar\s*{[\s\S]*height:\s*76px/);
  assert.match(styles, /\.home-logo strong\s*{[\s\S]*font-size:\s*24px/);
  assert.doesNotMatch(html, /class="platform-tabs"/);
  assert.doesNotMatch(html, /data-top-section=/);
  assert.match(styles, /\.search-box\s*{[\s\S]*font-size:\s*17px/);
  assert.match(styles, /\.store-workspace\s*{[\s\S]*bottom:\s*0/);
  assert.match(styles, /\.window-maximize::before\s*{/);
});

test("home chrome adapts when the window is not wide enough for every top control", () => {
  assert.match(styles, /\.home-nav\s*{[\s\S]*min-width:\s*0/);
  assert.match(styles, /\.search-form\s*{[\s\S]*flex:\s*0 1 560px/);
  assert.match(styles, /\.home-tools\s*{[\s\S]*min-width:\s*max-content/);
  assert.match(styles, /@media\s*\(max-width:\s*1500px\)/);
  assert.doesNotMatch(html, /class="platform-tabs"/);
});

test("primary game workspace uses a local content iframe like a platform shell", () => {
  assert.match(html, /game-launch-workspace/);
  assert.match(html, /<iframe[\s\S]*class="content-frame"/);
  assert.match(html, /src="\.\/pages\/mxd_ingame\.html"/);
  assert.match(script, /contentFrame/);
  assert.match(script, /loadContentFrame/);
});

test("game iframe reference links use a child window instead of black-screening the main iframe", () => {
  const openReferenceBody = script.slice(
    script.indexOf("function openEmbeddedReference"),
    script.indexOf("function openReferenceChild")
  );
  const messageBody = script.slice(
    script.indexOf('window.addEventListener("message"'),
    script.indexOf('window.addEventListener("nova-download-start"')
  );

  assert.match(script, /openEmbeddedReference/);
  assert.match(openReferenceBody, /loadContentFrame\(resolvedUrl\)/);
  assert.doesNotMatch(openReferenceBody, /openReferenceWindow\(resolvedUrl,\s*title\s*\|\|\s*resolvedUrl\)/);
  assert.match(messageBody, /data\.type === "nova-open-reference"/);
  assert.match(messageBody, /openReferenceChild\(data\.url,\s*data\.title\)/);
  assert.doesNotMatch(messageBody, /openEmbeddedReference\(data\.url,\s*data\.title\)/);
  assert.match(html, /class="reference-window"/);
  assert.match(html, /class="reference-frame"/);
  assert.match(html, /data-role="reference-frame"/);
  assert.match(script, /function\s+openReferenceWindow\(/);
  assert.match(script, /function\s+openReferenceChild\(/);
  assert.match(script, /referenceFrame\.setAttribute\("src", resolvedUrl\)/);
  assert.match(script, /openReferenceChild:\s*openReferenceChild/);
  assert.match(styles, /\.reference-browser\.is-open\s*{[\s\S]*display:\s*flex/);
  assert.match(styles, /\.reference-window\s*{/);
});

test("native shell proxies trusted MapleStory documents so X-Frame-Options cannot black-screen the iframe", () => {
  assert.match(cefClientHeader, /public CefRequestHandler/);
  assert.match(cefClientHeader, /public CefResourceRequestHandler/);
  assert.match(cefClientHeader, /GetRequestHandler\(\)\s+override/);
  assert.match(cefClientHeader, /GetResourceRequestHandler\(/);
  assert.match(cefClientImpl, /class TrustedFrameResourceHandler/);
  assert.match(cefClientImpl, /GetResourceHandler\(/);
  assert.match(cefClientImpl, /mxd\.web\.sdo\.com/);
  assert.match(cefClientImpl, /mxdact\.web\.sdo\.com/);
  assert.match(cefClientImpl, /RT_SUB_FRAME/);
  assert.match(cefClientImpl, /WINHTTP_ACCESS_TYPE_DEFAULT_PROXY/);
  assert.match(nativeProject, /winhttp\.lib/);
  assert.doesNotMatch(cefClientImpl, /disable-web-security/);
});

test("native CEF target-blank popups are redirected into the shell child window", () => {
  assert.match(cefClientHeader, /OnBeforePopup\(/);
  assert.match(cefClientImpl, /CefClientImpl::OnBeforePopup/);
  assert.match(cefClientImpl, /openReferenceChild/);
  assert.match(cefClientImpl, /target_url/);
});

test("sidebar navigation exposes product sections from the design document", () => {
  assert.match(html, /data-action="focus-mxd-home"/);
  for (const section of ["store", "library", "downloads", "community", "settings"]) {
    assert.match(html, new RegExp(`data-section="${section}"`));
  }
  assert.doesNotMatch(html, /data-top-section=/);
});

test("document feature modules are represented in the shell", () => {
  assert.match(html, /feature-hub/);
  for (const feature of ["auth", "library", "download", "patch", "community", "settings", "telemetry"]) {
    assert.match(html, new RegExp(`data-feature="${feature}"`));
  }
});

test("P1 product modules have concrete client panels", () => {
  for (const section of ["community", "friends", "assistant", "developer"]) {
    assert.match(html, new RegExp(`data-section="${section}"`));
    assert.match(html, new RegExp(`data-role="${section}-panel"`));
  }
});

test("bridge fallback covers assistant, social, and developer commands", () => {
  for (const command of ["game.repair", "social.party.create", "developer.manifest.validate"]) {
    assert.match(html + script + nativeBridge, new RegExp(command.replace(".", "\\.")));
  }
});

test("hidden login overlay cannot intercept home shell input", () => {
  assert.match(nativeApp, /loginSdk_\.IsVisible\(\)/);
  assert.match(loginAdapter, /!visible_/);
});

test("native login success returns to the window thread before touching CEF", () => {
  assert.match(nativeApp, /PostMessageW\(mainWindow_\.GetHwnd\(\),\s*kLoginSuccessMessage/);
  assert.match(nativeApp, /void NovaGameBoxApp::HandleLoginSuccess\(\)/);
  assert.match(nativeApp, /HandleLoginSuccess\(\);\s*handled = true;/);
});

test("native executables embed the generated Nova icon", () => {
  assert.match(mainWindow, /IDI_NOVAGAMEBOX/);
  assert.match(nativeProject, /NovaGameBox\.rc/);
  assert.match(nativeProject, /resources\\nova\.ico/);
  assert.match(updaterProject, /NovaGameBoxUpdater\.rc/);
  assert.match(updaterProject, /\.\.\\NovaGameBox\\resources\\nova\.ico/);
});

test("native project paths resolve from the repository root when built directly", () => {
  assert.match(nativeProject, /<RepoRoot>\$\(MSBuildThisFileDirectory\)\.\.\\\.\.\\/);
  assert.match(nativeProject, /<CefRoot>\$\(RepoRoot\)CefProject\\/);
  assert.match(nativeProject, /<OutDir>\$\(RepoRoot\)bin\\\$\(Configuration\)\\/);
  assert.match(nativeProject, /<IntDir>\$\(RepoRoot\)obj\\\$\(Configuration\)\\\$\(ProjectName\)\\/);
  assert.match(nativeProject, /\$\(RepoRoot\)frontend\\app/);
  assert.match(nativeProject, /\$\(RepoRoot\)asset/);
}
);

test("native shell starts larger and clamps the default window to the work area", () => {
  assert.match(nativeApp, /mainWindow_\.Create\(instance_,\s*L"NovaGameBox",\s*1600,\s*900\)/);
  assert.match(mainWindow, /requestedWidth/);
  assert.match(mainWindow, /std::min\(requestedWidth/);
  assert.match(mainWindow, /workArea\.right - workArea\.left/);
});

test("native rendering resizes the swap chain and CEF view instead of scaling stale frames", () => {
  assert.match(dxRenderHeader, /void Resize\(int width, int height\)/);
  assert.match(dxRenderImpl, /Dx11RenderContext::Resize\(int width, int height\)/);
  assert.match(dxRenderImpl, /ResizeBuffers\(0,\s*static_cast<UINT>\(width_\),\s*static_cast<UINT>\(height_\)/);
  assert.match(nativeApp, /message == WM_SIZE && wParam != SIZE_MINIMIZED/);
  assert.match(nativeApp, /renderContext_\.Resize\(LOWORD\(lParam\), HIWORD\(lParam\)\)/);
  assert.match(cefOsrHost, /GetClientRect\(hostHwnd_, &clientRect\)/);
  assert.match(cefClientImpl, /Invalidate\(PET_VIEW\)/);
});

test("CEF shell avoids viewport-min width expressions that can collapse to zero", () => {
  assert.doesNotMatch(styles, /width:\s*min\([^;]*100vw/i);
  assert.doesNotMatch(styles, /width:\s*min\([^;]*calc\(/i);
});

test("MapleStory page uses live SDO data endpoints with local fallback", () => {
  for (const endpoint of [
    "https://news-my.web.sdo.com/UniInterface/data/mxd_news_list_ingame.ashx?timestamp=1778582133545",
    "https://news-my.web.sdo.com/UniInterface/data/mxd_news_scroll_ingame.ashx"
  ]) {
    assert.match(mxdHtml, new RegExp(endpoint.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")));
  }

  assert.match(mxdScript, /window\.MxdNewsData/);
  assert.match(mxdHtml + mxdCss, /asset\/images\/background\.jpg/);
});

test("MapleStory iframe relies on LauncherSkin baked-in logo and health notice", () => {
  assert.match(mxdHtml, /class="mxd-logo"/);
  assert.doesNotMatch(mxdHtml, /logo\.png/);
  assert.doesNotMatch(mxdHtml, /health-warning/);
  assert.doesNotMatch(mxdCss, /\.mxd-logo img/);
  assert.doesNotMatch(mxdCss, /\.health-warning/);
  assert.match(mxdCss, /\.skin-stage::after\s*{[\s\S]*bottom:\s*0/);
  assert.match(mxdCss, /\.skin-stage::after\s*{[\s\S]*height:\s*44px/);
});

test("MapleStory iframe keeps LauncherSkin proportions without oversizing carousel content", () => {
  assert.match(mxdCss, /width:\s*1280px/);
  assert.match(mxdCss, /height:\s*730px/);
  assert.match(mxdCss, /transform:\s*scale\(var\(--mxd-scale/);
  assert.match(mxdCss, /body::before\s*{[\s\S]*background:\s*url\("\.\.\/asset\/images\/background\.jpg"\) center \/ cover no-repeat/);
  assert.match(mxdCss, /\.feature-board\s*{[\s\S]*width:\s*832px/);
  assert.match(mxdCss, /\.carousel-card\s*{[\s\S]*width:\s*360px/);
  assert.match(mxdCss, /\.carousel-card\s*{[\s\S]*height:\s*305px/);
  assert.match(mxdCss, /\.slide-link img\s*{[\s\S]*object-fit:\s*fill/);
  assert.doesNotMatch(mxdCss, /\.slide-link img\s*{[\s\S]*object-fit:\s*cover/);
  assert.match(mxdCss, /--feature-gap:\s*56px/);
  assert.match(mxdCss, /\.news-card\s*{[\s\S]*left:\s*calc\(360px \+ var\(--feature-gap\)\)/);
  assert.match(mxdCss, /\.news-card\s*{[\s\S]*width:\s*calc\(472px - var\(--feature-gap\)\)/);
  assert.match(mxdCss, /\.news-tabs a\s*{[\s\S]*font-size:\s*24px/);
  assert.match(mxdCss, /\.tab-line\s*{[\s\S]*margin:\s*18px 0 12px/);
  assert.match(mxdCss, /\.news-list li\s*{[\s\S]*grid-template-columns:\s*minmax\(0,\s*1fr\)\s*96px/);
  assert.match(mxdCss, /\.news-list li\s*{[\s\S]*height:\s*25px/);
  assert.match(mxdCss, /\.news-list a\s*{[\s\S]*font-size:\s*15px/);
  assert.match(mxdCss, /\.news-list time\s*{[\s\S]*font-size:\s*15px/);
  assert.match(mxdCss, /\.video-card\s*{[\s\S]*width:\s*201px/);
  assert.match(mxdPage, /updateCanvasScale/);
  assert.match(mxdPage, /Math\.min\(viewportWidth \/ 1280, viewportHeight \/ 730\)/);
  assert.doesNotMatch(mxdPage, /Math\.max\(viewportWidth \/ 1280, viewportHeight \/ 730\)/);
});

test("recently played sidebar is populated only from runtime game data", () => {
  assert.match(script, /function\s+getRecentGames/);
  assert.match(script, /function\s+getLibraryGames/);
  assert.doesNotMatch(script, /recentGames && catalog\.recentGames\.length \? catalog\.recentGames : catalog\.demoGames/);
  assert.doesNotMatch(script, /catalog\.recentGames = scanned\.length \? scanned : catalog\.demoGames/);
});

test("library panel does not render hard-coded demo games before local scan data exists", () => {
  assert.match(html, /data-role="library-empty"/);
  assert.match(script, /var\s+libraryEmpty/);
  assert.match(script, /libraryEmpty\.style\.display/);
  assert.doesNotMatch(script, /return catalog\.demoGames\s*\|\|\s*\[\]/);
  assert.doesNotMatch(nativeBridge, /demoGames\.map/);
});

test("MapleStory hero content aligns with the LauncherSkin first viewport", () => {
  assert.match(mxdCss, /\.mxd-logo\s*{[\s\S]*top:\s*0/);
  assert.match(mxdCss, /\.rating-badge\s*{[\s\S]*top:\s*0/);
  assert.match(mxdCss, /\.feature-board\s*{[\s\S]*top:\s*70px/);
  assert.match(mxdCss, /\.video-card\s*{[\s\S]*top:\s*147px/);
});

test("MapleStory iframe does not expose unavailable update or download actions", () => {
  assert.doesNotMatch(mxdHtml, /update-panel/);
  assert.doesNotMatch(mxdHtml, /start-update/);
  assert.doesNotMatch(mxdPage, /nova-download-start/);
});

test("sidebar commands cover store, library, community, downloads, and settings", () => {
  for (const section of ["store", "library", "community", "downloads", "settings"]) {
    assert.match(html, new RegExp(`data-section="${section}"`));
  }
});

test("shell script wires native-backed workflows", () => {
  for (const command of ["game.scan", "game.add", "game.launch", "download.list", "download.start"]) {
    assert.match(script, new RegExp(command.replace(".", "\\.")));
  }

  for (const behavior of ["setActiveSection", "renderDownloadTasks", "openEmbeddedReference", "openAddGameModal", "manualAddGame"]) {
    assert.match(script, new RegExp(behavior));
  }
});

test("left rail exposes PC_DAOYU-style add local game flow", () => {
  assert.match(html, /class="store-main-row"/);
  assert.match(html, /class="rail-add-game"[^>]*data-action="open-add-game"/);
  assert.match(html, /data-role="add-game-modal"/);
  assert.match(html, /添加本地游戏/);
  assert.match(html, /data-role="add-game-status"/);
  assert.match(html, /data-role="add-game-scanner"/);
  assert.match(html, /data-role="add-game-grid"/);
  assert.match(html, /data-action="manual-add-game"/);
  assert.match(html, /data-action="confirm-add-games"/);
  assert.match(styles, /\.add-game-modal/);
  assert.match(styles, /\.add-game-card/);
});

test("add local game dialog uses Nova styling and shows an automatic scan animation", () => {
  assert.match(styles, /\.add-game-window\s*{[\s\S]*background:\s*#10151c/);
  assert.match(styles, /\.add-game-modal\.is-scanning/);
  assert.match(styles, /@keyframes\s+scanSweep/);
  assert.match(styles, /@keyframes\s+scannerOrbit/);
  assert.doesNotMatch(styles, /#ffd329/);
  assert.match(script, /minimumScanDuration/);
  assert.match(script, /addGameModal\.classList\.add\("is-scanning"\)/);
  assert.match(script, /addGameModal\.classList\.remove\("is-scanning"\)/);
});

test("top-right tools expose WeGame-like hover labels", () => {
  for (const label of ["社交", "消息盒子", "下载管理器", "账号", "设置", "最小化", "最大化", "关闭"]) {
    assert.match(html, new RegExp(`<span class="tool-tip">${label}</span>`));
  }

  assert.match(html, /class="tool-icon tool-download"[^>]*data-section="downloads"/);
  assert.match(styles, /\.home-tools \.tool-tip\s*{[\s\S]*background:\s*#111418/);
  assert.match(styles, /\.home-tools [^{]+:hover \.tool-tip\s*{[\s\S]*opacity:\s*1/);
});

test("refresh control reloads the current embedded page instead of resetting state", () => {
  assert.match(html, /class="nav-control nav-back"[^>]*data-action="focus-mxd-home"/);
  assert.match(html, /class="nav-control nav-refresh"[^>]*data-action="refresh-frame"/);
  assert.match(script, /function\s+refreshContentFrame\(\)/);
  assert.match(script, /actionName === "refresh-frame"/);
  assert.match(script, /contentFrame\.contentWindow\.location\.reload\(\)/);
});

test("search box behaves like a real changing search prompt", () => {
  assert.match(html, /class="search-box"[^>]*placeholder=/);
  assert.doesNotMatch(html, /class="search-box"[^>]*value=/);
  assert.match(script, /var\s+searchSuggestions\s*=/);
  assert.match(script, /function\s+cycleSearchPlaceholder\(\)/);
  assert.doesNotMatch(script, /searchInput\.value\s*=\s*title\s*\|\|\s*resolvedUrl/);
});

test("game manifest defines MapleStory scan and launch rules", () => {
  const maple = gameManifest.games.find((game) => game.id === "mxd");

  assert.ok(maple);
  assert.equal(maple.name, "冒险岛");
  assert.equal(maple.storePage, "./pages/mxd_ingame.html");
  assert.equal(maple.launch.start, "MapleStory.exe");
  assert.equal(maple.launch.client, "MapleStory.exe");
  assert.equal(maple.launch.loginPath, "SDO\\sdologinentry.dll");
  assert.deepEqual(maple.scan.requiredFiles, ["MapleStory.exe", "WzMs.dll"]);
  assert.match(maple.downloadUrl, /^https:\/\/mxd\.web\.sdo\.com\//);
});

test("game manifest defines LaTale scan and launch rules", () => {
  const latale = gameManifest.games.find((game) => game.id === "latale");

  assert.ok(latale);
  assert.equal(latale.name, "彩虹岛Online");
  assert.equal(latale.assets.icon, "./asset/games/latale/icon.png");
  assert.equal(latale.launch.start, "LaTaleLauncher.exe");
  assert.equal(latale.launch.client, "LaTaleClient.exe");
  assert.deepEqual(latale.scan.requiredFiles, ["LaTaleLauncher.exe", "LaTaleClient.exe"]);
  assert.ok(latale.scan.folderHints.includes("彩虹岛Online"));
  assert.ok(latale.scan.folderHints.includes("LaTale"));
  assert.ok(existsSync(join(root, "app", "asset", "games", "latale", "icon.png")));
});

test("native scanner checks download folders for locally extracted game packages", () => {
  assert.match(gameService, /Downloads/);
  assert.match(gameService, /feishudownload/);
});

test("native game service emits UTF-8 safe game status labels", () => {
  assert.doesNotMatch(gameService, /"[^"\n]*(?:已安装|可启动|可下载|未安装)[^"\n]*"/u);
  assert.match(gameService, /kInstalledStatusUtf8/);
  assert.match(gameService, /kDownloadableStatusPrefixUtf8/);
  assert.match(gameService, /kNotInstalledStatusUtf8/);
});

test("game cards derive safe status text and render real icon images", () => {
  assert.match(script, /function\s+getDisplayStatus\(/);
  assert.match(script, /hasBrokenText\(/);
  assert.doesNotMatch(script, /escapeHtml\(game\.status\s*\|\|/);
  assert.match(script, /function\s+renderGameIcon\(/);
  assert.match(script, /game\.iconUrl/);
  assert.match(script, /getGameAsset\(/);
  assert.match(gameCatalog, /gameAssets/);
  assert.match(gameCatalog, /latale:\s*{\s*iconUrl:\s*"\.\/asset\/games\/latale\/icon\.png"/);
  assert.match(styles, /\.game-icon\.has-image/);
  assert.match(styles, /\.game-icon img/);
  assert.match(gameService, /iconUrl/);
  assert.match(gameService, /sizeText/);
});

test("local game items support WeGame-style left click details and right click actions", () => {
  assert.match(html, /data-role="game-detail-shell"/);
  assert.match(html, /data-role="game-detail-frame"/);
  assert.match(html, /data-role="game-detail-launch"/);
  assert.match(html, /data-role="game-context-menu"/);
  assert.match(html, /<\/main>\s*<nav class="game-context-menu"/);
  for (const action of ["pin", "remove", "repair", "open-install-dir", "uninstall"]) {
    assert.match(html, new RegExp(`data-game-menu-action="${action}"`));
  }

  assert.match(script, /function\s+openGameDetail\(/);
  assert.match(script, /function\s+openGameContextMenu\(/);
  assert.match(script, /gameDetailShell\.setAttribute\("data-game-entry",\s*"detail"\)/);
  assert.match(script, /gameDetailShell\.setAttribute\("data-game-id",\s*game\.id\)/);
  assert.match(script, /event\.preventDefault\(\)/);
  assert.match(script, /addEventListener\("contextmenu"[\s\S]*,\s*true\)/);
  assert.match(script, /game\.openInstallDir/);
  assert.match(script, /game\.uninstall/);
  assert.match(script, /game\.remove/);

  assert.match(styles, /\.game-detail-shell/);
  assert.match(styles, /\.game-context-menu/);

  assert.match(nativeApp, /game\.openInstallDir/);
  assert.match(nativeApp, /game\.uninstall/);
  assert.match(nativeApp, /game\.remove/);
  assert.match(cefOsrHost, /WM_RBUTTONDOWN/);
  assert.match(cefOsrHost, /WM_RBUTTONUP/);
  assert.match(cefOsrHost, /MBT_RIGHT/);
  assert.match(gameService, /OpenInstallDirectory/);
  assert.match(gameService, /UninstallGame/);
  assert.match(gameService, /FindUninstaller/);
});

test("native game service implements manifest-backed scan, list, and launch", () => {
  assert.doesNotMatch(gameService, /no local games detected/);
  assert.doesNotMatch(gameService, /not implemented/);
  assert.match(gameService, /games\.json/);
  assert.match(gameService, /library\.json/);
  assert.match(gameService, /requiredFiles/);
  assert.match(gameService, /ScanInstalledGames/);
  assert.match(nativeApp, /game\.add/);
  assert.match(gameService, /AddLocalGame/);
  assert.match(gameService, /SHBrowseForFolderW|IFileDialog/);
  assert.match(gameService, /ListInstalledGames/);
  assert.match(gameService, /LaunchGame/);
  assert.match(gameService, /ShellExecuteW|CreateProcessW/);
});
