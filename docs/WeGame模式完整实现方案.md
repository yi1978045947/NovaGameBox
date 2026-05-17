# NovaGameBox WeGame 模式完整实现方案

## 1. 目标

NovaGameBox 的目标不是单纯嵌一个网页，而是做成 WeGame 类似的游戏盒子客户端：

- 启动器负责自更新、资源检查、CEF 初始化、窗口壳和 DX11 合成。
- 登录使用现有 SDO SDK，SDK 登录界面通过 `ISDOADx11` 叠在 CEF 网页上层。
- 登录后进入主壳，主壳包含顶部任务栏、左侧游戏栏、底部下载栏和中间 iframe 内容区。
- 中间 iframe 可加载本地页面、远程 URL、游戏详情页、资讯页、活动页。
- iframe 内点击外链时，不破坏主壳，而是打开 WeGame 风格的参考浏览器层。
- C++ 通过 NativeBridge 提供更新、登录、下载、扫描本地游戏、启动游戏等能力。

## 2. 当前工程结构

```text
NovaGameBox/
  NovaGameBox.sln
  asset/images/                         游戏页本地资源
  CefProject/cef_binary_109...           CEF 109 32 位工程与 libcef_dll_wrapper
  docs/
    游戏盒子新工程架构设计.md
    WeGame模式完整实现方案.md
  frontend/app/
    index.html                           外层壳：启动、登录、home shell
    app.js                               外层状态机、iframe 控制、Native 调用
    native_bridge.js                     cefQuery Promise 封装
    game_catalog.js                      本地游戏列表数据源占位
    pages/
      mxd_ingame.html                    冒险岛 iframe 内容页
      mxd_ingame.css
      mxd_news_data.js                   接口数据快照
      store.html                         通用商店页占位
      store.css
  src/NovaGameBox/
    entry/main.cpp
    app/NovaGameBoxApp.*                 主应用编排
    window/MainWindow.*                  无标题栏 Win32 窗口
    render/Dx11RenderContext.*           DX11 SwapChain + CEF 纹理绘制
    cef/CefOsrHost.*                     CEF 109 OSR 宿主
    cef/CefClientImpl.*                  CEF RenderHandler + MessageRouter
    bridge/NativeBridge.*                JS/C++ 命令分发
    login/LoginSdkAdapter.*              SDO SDK 登录接入
    update/UpdateService.*               更新检查/更新器调度
    download/DownloadService.*           下载任务接口骨架
    game/GameService.*                   本地游戏扫描/启动接口骨架
    SdoInclude/                          SDO SDK 头文件
  src/NovaGameBoxUpdater/                独立更新器骨架
```

## 3. WeGame 模式总体架构

```mermaid
flowchart TD
    A["NovaGameBox.exe"] --> B["Win32 无标题栏窗口"]
    B --> C["DX11 SwapChain"]
    C --> D["CEF 109 OSR 浏览器"]
    C --> E["SDO DX11 登录 Overlay"]
    D --> F["frontend/app/index.html 外层壳"]
    F --> G["启动更新页"]
    F --> H["SDK 登录承载页"]
    F --> I["Home Shell"]
    I --> J["顶部任务栏"]
    I --> K["左侧本地游戏栏"]
    I --> L["中间 iframe content-frame"]
    I --> M["底部下载栏"]
    I --> N["reference-browser 参考浏览器层"]
    L --> O["游戏资讯/商店/详情 URL"]
    F --> P["NativeBridge cefQuery"]
    P --> Q["UpdateService"]
    P --> R["LoginSdkAdapter"]
    P --> S["DownloadService"]
    P --> T["GameService"]
```

设计重点：

- **外层壳永远不被业务页面替换**：顶部、左侧、底部、窗口按钮一直属于 `index.html`。
- **业务内容全部放进 iframe**：商城、资讯、活动、游戏详情都通过 URL 切换。
- **参考页独立打开**：iframe 内链接通过 `postMessage` 请求外层打开 `reference-browser`。
- **Native 能力统一命令化**：前端不直接碰 Win32、SDK、文件系统、下载器，只调用命令。

## 4. 启动与更新流程

```mermaid
sequenceDiagram
    participant EXE as NovaGameBox.exe
    participant CEF as CEF OSR
    participant UI as index.html
    participant Native as NativeBridge
    participant Update as UpdateService
    participant Updater as NovaGameBoxUpdater.exe

    EXE->>EXE: CefExecuteProcess 多进程分流
    EXE->>EXE: 创建无标题栏 Win32 窗口
    EXE->>EXE: 创建 DX11 Device/SwapChain
    EXE->>CEF: CefInitialize + CreateBrowser(Windowless)
    CEF->>UI: 加载 frontend/app/index.html
    UI->>UI: 显示 update screen
    UI->>Native: app.checkUpdate
    Native->>Update: CheckForUpdates
    Update-->>Native: hasUpdate/version/channel
    Native-->>UI: JSON
    alt 需要强制更新
        UI->>Native: app.update
        Native->>Update: StartUpdate
        Update->>Updater: 启动独立更新器
        Updater->>Updater: 下载/校验/替换/重启
    else 无需更新
        UI->>UI: 切到 SDK 登录承载页
    end
```

当前实现状态：

- `app.checkUpdate` 已接入，返回开发调试结果。
- `NovaGameBoxUpdater` 已加入 solution，当前是占位 Win32 工程。
- PostBuild 会复制 CEF、frontend、asset 和 sdo 运行包。

后续要补：

- 版本清单协议。
- 强更/灰度/可选更新策略。
- 更新器等待主程序退出、替换文件、回滚。

## 5. 登录流程

```mermaid
sequenceDiagram
    participant UI as 登录承载页
    participant Native as NativeBridge
    participant Login as LoginSdkAdapter
    participant SDK as SDO SDK
    participant DX as DX11 SwapChain

    UI->>Native: login.open
    Native->>Login: ShowLogin
    Login->>SDK: ISDOADx11::Initialize(device, swapChain, false)
    Login->>SDK: ISDOAApp4::SetOwnerWindow(hwnd)
    Login->>SDK: ISDOAApp4::SetLoginMode(1)
    Login->>SDK: ISDOAApp::ShowLoginDialog(callback)
    loop 每帧
        DX->>CEF: 绘制 iframe/login 背景
        DX->>SDK: ISDOADx11::Render 登录层
    end
    loop 窗口消息
        Native->>SDK: ISDOADx11::OnWindowProc
        SDK-->>Native: SDOA_OK 表示吃掉消息
    end
    SDK-->>Login: LoginCallback(SDOA_OK)
    Login->>Native: loginSuccessCallback
    Native->>UI: ExecuteJavaScript(onNativeLoginSuccess)
    UI->>UI: 切到 Home Shell
    UI->>Native: game.scan
```

关键点：

- CEF 页面是底图，SDK 登录是 DX11 Overlay。
- SDK DX11 初始化延迟到第一次 `ShowLogin`，避免启动卡住。
- 登录成功后不重载整个浏览器，只切换外层壳状态。

## 6. Home Shell 与 iframe 模式

```mermaid
flowchart LR
    A["Home Shell index.html"] --> B["home-taskbar 顶部任务栏"]
    A --> C["store-rail 左侧本地游戏栏"]
    A --> D["content-frame 中间 iframe"]
    A --> E["home-bottom-dock 底部下载栏"]
    D --> F["mxd_ingame.html"]
    D --> G["store.html"]
    D --> H["远程 URL"]
    F -- "postMessage open reference" --> A
    A --> I["reference-browser 覆盖层"]
```

顶部任务栏行为：

```text
back       -> contentFrame.contentWindow.history.back()
forward    -> contentFrame.contentWindow.history.forward()
reload     -> contentFrame.contentWindow.location.reload()
search     -> URL 直接加载；非 URL 转搜索地址
minimize   -> window.minimize
maximize   -> window.maximize
close      -> window.close
```

中间 iframe 当前默认：

```text
./pages/mxd_ingame.html
```

后续可以按菜单切换：

```text
./pages/store.html
https://store.example.com/
https://game.example.com/detail?id=xxx
https://event.example.com/activity?id=xxx
```

## 7. 参考浏览器打开流程

```mermaid
sequenceDiagram
    participant Page as iframe 内容页
    participant Shell as index.html 外层壳
    participant Ref as reference-browser
    participant Remote as 目标 URL

    Page->>Page: 用户点击新闻/轮播链接
    Page->>Shell: postMessage({type,url,title})
    Shell->>Ref: 显示 reference-browser
    Ref->>Remote: reference-frame.src = url
    Shell->>Ref: 标题栏显示 title
    Ref->>Ref: 支持回退/前进/刷新/复制链接/关闭
```

这对应 WeGame 的“在客户端内打开一个新参考窗口”的体验，不会让主商城 iframe 丢失状态。

## 8. 冒险岛 iframe 页面

页面文件：

```text
frontend/app/pages/mxd_ingame.html
frontend/app/pages/mxd_ingame.css
frontend/app/pages/mxd_news_data.js
```

数据来源：

```text
https://news-my.web.sdo.com/UniInterface/data/mxd_news_list_ingame.ashx?timestamp=1778582133545
https://news-my.web.sdo.com/UniInterface/data/mxd_news_scroll_ingame.ashx
```

当前策略：

- 开发阶段把接口响应固化为 `mxd_news_data.js`。
- 页面根据 `tabs` 渲染新闻/活动/促销/公告。
- 页面根据 `scroll` 渲染轮播图和分页点。
- 背景图、适龄提示来自 `asset/images`，构建后复制到 `frontend/app/asset/images`。

后续实时方案：

- C++ 增加 `http.get` 或 `content.fetchNews` 命令，由 Native 代理请求，避免 file:// 跨域问题。
- 或者用本地轻量 HTTP server 托管前端资源。

## 9. 下载游戏流程

```mermaid
sequenceDiagram
    participant UI as Home Shell
    participant Native as NativeBridge
    participant Download as DownloadService
    participant Worker as 下载器/更新器

    UI->>Native: download.start({gameId})
    Native->>Download: StartDownload
    Download-->>Native: task(id,state,progress,sizeText)
    Native-->>UI: JSON
    UI->>UI: 底部下载栏显示 queued/downloading
    loop 后续轮询或事件推送
        UI->>Native: download.list
        Native->>Download: ListTasks
        Download-->>UI: tasks
    end
    Download->>Worker: 真正下载/断点续传/校验/解压
```

当前实现状态：

- `DownloadService` 已创建。
- `download.start/list/pause/resume` 命令已注册。
- 底部下载按钮已接 `download.start`，并显示返回状态。

后续要补：

- 下载任务持久化。
- 多线程/断点续传。
- hash 校验、解压、磁盘空间检查。
- 下载完成后写入本地游戏 manifest。

## 10. 本地游戏扫描与启动流程

```mermaid
sequenceDiagram
    participant UI as Home Shell
    participant Native as NativeBridge
    participant Game as GameService
    participant OS as Windows

    UI->>Native: game.scan
    Native->>Game: ScanInstalledGames
    Game->>OS: 扫描安装目录/注册表/快捷方式/manifest
    Game-->>Native: games[]
    Native-->>UI: JSON
    UI->>UI: 渲染左侧最近在玩/我的游戏
    UI->>Native: game.launch({gameId})
    Native->>Game: LaunchGame
    Game->>OS: CreateProcess(exe,args)
```

当前实现状态：

- `GameService::ScanInstalledGames` 返回空列表，占位协议已固定。
- `GameService::LaunchGame` 已有命令入口。
- 左侧栏默认显示空状态，不写死假游戏。

后续扫描来源：

- 盒子自己的 `games/*.json` manifest。
- 注册表卸载项。
- 约定安装目录。
- 桌面/开始菜单快捷方式。
- 下载完成后写入的本地 manifest。

## 11. NativeBridge 命令表

| 命令 | 方向 | 当前状态 | 说明 |
|---|---|---|---|
| `window.minimize` | JS -> C++ | 已实现 | 最小化主窗口 |
| `window.maximize` | JS -> C++ | 已实现 | 最大化/还原 |
| `window.close` | JS -> C++ | 已实现 | 关闭主窗口 |
| `window.drag` | JS -> C++ | 已实现 | 无标题栏拖动 |
| `app.checkUpdate` | JS -> C++ | 已实现占位 | 检查启动器更新 |
| `app.update` | JS -> C++ | 已实现占位 | 调度更新器 |
| `login.open` | JS -> C++ | 已实现 | 打开 SDO SDK 登录 |
| `login.close` | JS -> C++ | 已实现 | 隐藏登录层 |
| `game.scan` | JS -> C++ | 已实现占位 | 扫描本地游戏 |
| `game.list` | JS -> C++ | 已实现占位 | 返回本地游戏列表 |
| `game.launch` | JS -> C++ | 已实现占位 | 启动游戏 |
| `download.list` | JS -> C++ | 已实现占位 | 下载任务列表 |
| `download.start` | JS -> C++ | 已实现占位 | 创建下载任务 |
| `download.pause` | JS -> C++ | 已实现占位 | 暂停下载 |
| `download.resume` | JS -> C++ | 已实现占位 | 恢复下载 |

## 12. 后续落地顺序

1. 把 `UpdateService` 接版本清单。
2. 把 `GameService` 接本地 manifest 和安装目录扫描。
3. 把 `DownloadService` 接真实下载 worker。
4. 把 iframe 内容页从本地 HTML 切到真实远程 URL 或 Native 代理请求。
5. reference-browser 增加真实地址栏、加载状态、错误页。
6. 统一 UI 资源规范：图标、游戏封面、banner、活动图片都进入资源管理或 CDN。
7. 增加日志与排障页：CEF 加载失败、SDK 登录失败、下载失败、启动失败都可在 UI 展示。
