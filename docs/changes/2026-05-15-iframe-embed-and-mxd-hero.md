# 2026-05-15 iframe 内嵌打开与冒险岛首屏调整

## 背景

用户反馈 iframe 嵌入页点击新闻/活动链接时没有在盒子内打开，而是弹出“链接预览”卡片；同时登录后的冒险岛嵌入页上半部分与 `LauncherSkin3.0` 参考图不一致，首屏内容偏低。

## 根因

- `frontend/app/pages/mxd_page.js` 会把 iframe 内链接通过 `postMessage({ type: "nova-open-reference" })` 发给外层壳。
- 外层 `frontend/app/app.js` 的 `openReference()` 会打开 `reference-preview` 安全链接卡片，所以出现了截图中的弹窗。
- `frontend/app/pages/mxd_ingame.css` 中 logo、适龄提示、视频入口、轮播和新闻区域的 top 坐标整体偏低，不像 `LauncherSkin3.0` 首屏参考图。
- `frontend/package.json` 的 `npm test` 使用 `tests/*.test.mjs`，在当前 Windows/PowerShell 环境下不会被展开，导致测试命令本身失败。

## 改动

- `frontend/app/app.js`
  - 删除链接预览卡片相关状态与事件处理。
  - 新增 `openEmbeddedReference(url, title)`，将 iframe 内部链接解析后直接写入主 `content-frame.src`。
  - 搜索框、`data-content-url` 远程地址、`nova-open-reference` message 和自定义事件全部改为内嵌加载。

- `frontend/app/index.html`
  - 移除 `reference-preview` 链接预览卡片 DOM。
  - 保留 `reference-browser` 容器占位，避免破坏现有壳结构契约，但不再展示弹窗。

- `frontend/app/styles.css`
  - 删除链接预览卡片、URL 卡片、复制/打开按钮等样式。
  - `reference-browser` 即使被误加 `is-open` 也保持隐藏，避免旧逻辑再次弹层。

- `frontend/app/pages/mxd_ingame.css`
  - 将 `.mxd-logo` 与 `.rating-badge` 调整到顶部。
  - 将 `.feature-board` 调整到 `top: 70px`。
  - 将 `.video-card` 调整到 `top: 147px`。

- `frontend/tests/app-shell-contract.test.mjs`
  - 把旧的“链接预览卡片”契约改为“iframe 内链进入主 content-frame”。
  - 增加冒险岛首屏坐标契约，防止后续又偏离参考图。

- `frontend/package.json`
  - 将 `npm test` 改为显式测试文件路径，保证 Windows 下可直接运行。

## 验证

- `npm test` 已通过，17 个契约测试全部通过。

## 注意

远程站点如果服务器响应 `X-Frame-Options` 或 CSP `frame-ancestors` 禁止嵌入，浏览器内核仍可能拒绝展示。这次按需求移除了前端“安全链接卡片”兜底，行为改为优先在主 iframe 内打开。
