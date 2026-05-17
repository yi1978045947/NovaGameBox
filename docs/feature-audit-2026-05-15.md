# 2026-05-15 功能实现审计

审计依据：`docs/gamebox_project_design.docx`、`docs/WeGame模式完整实现方案.md`、当前 `src/NovaGameBox` 与 `frontend/app` 实现。

## 总体结论

当前工程已经具备 WeGame 模式的客户端骨架：Win32/DX11/CEF OSR 宿主、SDO 登录 SDK 接入、前端 update/login/home 三段式页面、iframe 内容区、NativeBridge 命令分发、下载/游戏/更新服务占位。

尚未达到功能文档中的 P0 完整上线标准。主要差距集中在真实账号会话、安全存储、游戏库扫描、下载更新 worker、manifest 校验、安装/启动闭环、后端服务、运营 CMS、支付/社区/好友/助手等业务闭环。

## P0 功能状态

| 功能 | 当前状态 | 证据/位置 | 缺口 |
|---|---|---|---|
| Win32 主窗口 | 已实现骨架 | `src/NovaGameBox/window/MainWindow.cpp` | 仍需完善 DPI、窗口 resize、托盘等细节 |
| DX11 渲染底座 | 已实现骨架 | `src/NovaGameBox/render/Dx11RenderContext.cpp` | 仅承担 CEF 纹理合成，复杂 UI 渲染能力未展开 |
| CEF OSR Web 宿主 | 已实现 | `src/NovaGameBox/cef/*` | 缺少导航白名单、弹窗策略、远程资源错误页 |
| JS Bridge | 已实现命令路由 | `src/NovaGameBox/bridge/*`、`frontend/app/native_bridge.js` | 参数解析仍是简易字符串解析，缺少 schema 校验和权限审计 |
| 启动更新检查 | 占位实现 | `src/NovaGameBox/update/UpdateService.cpp` | 没有版本清单、灰度、强更、自更新替换和回滚 |
| SDO 登录 SDK | 已接入 | `src/NovaGameBox/login/LoginSdkAdapter.cpp` | 缺少真实 session/token 回传、自动登录、安全存储 |
| 登录后 Web 主界面 | 已实现壳 | `frontend/app/index.html`、`frontend/app/app.js` | 商店/游戏库/下载中心多为 demo 或占位 |
| iframe 内容区 | 已实现并已修正内嵌打开 | `frontend/app/app.js`、`frontend/app/pages/mxd_ingame.html` | 远程站点禁止 iframe 时仍可能白屏，需要后续 Native 代理或错误页 |
| 首页/活动/公告 | 部分实现 | `frontend/app/pages/mxd_ingame.*` | 当前主要是冒险岛本地化页面和新闻 fallback |
| 商店列表/详情 | 占位 | `frontend/app/pages/store.html` | 无真实目录、详情页、权益、购买/领取 |
| 游戏库 | 占位 | `src/NovaGameBox/game/GameService.cpp` | `ScanInstalledGames` 返回空列表，没有本地 manifest/注册表/路径扫描 |
| 下载中心 | 占位 | `src/NovaGameBox/download/DownloadService.cpp` | `StartDownload` 只返回 queued demo task，没有下载 worker、断点续传、hash 校验 |
| 设置 | 前端占位 | `frontend/app/index.html` | 未持久化，Native 下载路径/限速/代理/缓存清理未落地 |
| 日志 | 部分实现 | `src/NovaGameBox/common/DiagnosticsLog.*` | 缺少全链路 trace、脱敏规范、上传入口 |
| 崩溃上报 | 未实现 | 文档要求 CrashReporter | 当前未见 Crashpad/Breakpad 或独立 CrashReporter |

## P1/P2 功能状态

| 功能 | 当前状态 | 说明 |
|---|---|---|
| 社区/攻略/评分 | 前端占位 | 有 community panel，但没有后端、发帖、评论、审核 |
| 好友/开黑 | 前端占位 | 有 friends panel 和 fallback command，没有 IM/presence/邀请链路 |
| 游戏助手 | 前端占位 | 有修复/截图/诊断按钮，没有真实修复、截图录像、云存档、覆盖层 |
| 开发者平台 | 前端占位 | 有 developer panel，没有 SDK 接入、版本发布、销售/运营报表 |
| 支付/订单/权益 | 未实现 | 未见 Order/Entitlement 服务或客户端联动 |
| 后端服务 | 未实现 | 文档中的 Auth/Catalog/Patch/Telemetry/CMS 等服务未在当前仓库落地 |
| 云游戏/直播/校园/会员 | 未实现 | 属于 P2 扩展范围，当前没有实现痕迹 |

## 近期建议

1. 先补 P0 下载闭环：manifest 数据结构、下载任务持久化、chunk 下载、hash 校验、安装目录写入。
2. 补游戏库闭环：本地 manifest、安装路径管理、扫描、启动参数、CreateProcess、启动失败提示。
3. 强化 Web 宿主安全：URL 白名单、Bridge schema、远程 iframe 加载失败页、CEF 弹窗/新窗口策略。
4. 补登录会话：登录成功后回传用户信息/token，使用 DPAPI 或等价方案安全存储 refresh token。
5. 把目前前端 demo 面板逐步接真实 Native/后端能力，避免 UI 看起来完成但业务不可用。
