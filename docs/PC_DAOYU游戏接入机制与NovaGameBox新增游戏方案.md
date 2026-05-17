# PC_DAOYU 游戏接入机制与 NovaGameBox 新增游戏方案

本文基于 `PC_DAOYU` 老客户端源码梳理“游戏如何添加、扫描、显示、启动”，并给出 NovaGameBox 新客户端的推荐接入方式。

## 1. PC_DAOYU 的整体链路

老客户端不是在前端写死游戏，而是通过“后端游戏清单 + 本地扫描模型 + 本地持久化”的方式工作。

核心链路如下：

```text
后端 /api/usercircle/queryGameList4PcClient
  -> GUserPlatClient 解析 game_list / client_cfg.pc_cfg
  -> GameModel 缓存游戏启动规则
  -> 扫描桌面、开始菜单、公共开始菜单、用户手动选择目录
  -> 用 gamefile 必备文件判断目录属于哪个游戏
  -> 写入本地 ugamedata.xml
  -> JS 调用 external.iggame.GetGameList / Scan / Launcher
  -> 本地 ShellExecuteW 启动游戏
```

主要代码位置：

| 模块 | 文件 | 作用 |
|---|---|---|
| JS 暴露接口 | `PC_DAOYU/src/JsGUserPlat/IGGame.cpp` | 暴露 `external.iggame.Launcher`、`Scan`、`AddGame`、`GetGameList` |
| Web 消息接收 | `PC_DAOYU/src/IeUI/WebReceiver.cpp` | 接收 JS 消息，转给 `CDaoyuManager` |
| UI/业务门面 | `PC_DAOYU/src/IeUI/DaoyuExternal.cpp` | 实现启动、添加、扫描、本地列表查询 |
| 后端游戏清单 | `PC_DAOYU/src/GUserPlatClient/DaoyuClient.cpp` | 请求 `/api/usercircle/queryGameList4PcClient` |
| 后端字段转换 | `PC_DAOYU/src/GUserPlatClient/Callback.h` | 把 `client_cfg.pc_cfg` 转成 `path/start/client/gameFiles` |
| 游戏规则缓存 | `PC_DAOYU/src/GameModel/GameLauncherData.cpp` | 缓存游戏识别规则，按 `gamefile` 判断目录 |
| 本地库持久化 | `PC_DAOYU/src/GameModel/LocalMachineData.cpp` | 写入、读取本地已安装游戏 |
| 自动扫描 | `PC_DAOYU/src/GameModel/LocalGameScanner.cpp` | 扫桌面/开始菜单快捷方式和目录 |
| 游戏启动 | `PC_DAOYU/src/GameModel/GameModel.cpp` | 从本地库取启动文件，`ShellExecuteW` 启动 |

## 2. 后端清单字段如何变成游戏识别规则

老客户端后端返回 `game_list`，每个游戏包含 `client_cfg`。其中 `client_cfg` 里有 `pc_cfg`，你的截图对应的就是这个结构。

示例：

```json
{
  "pc_cfg": {
    "category": 1,
    "version": "1",
    "size": "1",
    "download_url": "https://mxd.web.sdo.com/web7/download/down.html",
    "path": "SDO\\sdologinentry.dll",
    "start": "MapleStory.exe",
    "client": "MapleStory.exe",
    "gamefile": ["MapleStory.exe", "WzMs.dll"],
    "sort_index": 2
  }
}
```

在 `PC_DAOYU/src/GUserPlatClient/Callback.h` 中，老客户端只真正转换了这些字段：

| 后端字段 | 转换后字段 | 老客户端用途 |
|---|---|---|
| `game_id` | `gameId` | 本地库主键 |
| `game_name` | `gameName` | UI 显示名 |
| `game_status` | `gameStatus` | 是否展示，空值默认 `1` |
| `client_cfg.pc_cfg.path` | `path` | 登录/启动相关路径，传入模型但启动主链路基本未使用 |
| `client_cfg.pc_cfg.start` | `start` | 本地启动文件，例如 `MapleStory.exe` |
| `client_cfg.pc_cfg.client` | `client` | 客户端进程/主程序名 |
| `client_cfg.pc_cfg.gamefile` | `gameFiles` | 判断目录是否为该游戏的必备文件数组 |

注意：

- `download_url` 在老客户端 `GameModel` 中没有进入下载闭环。
- `sort_index` 在老客户端游戏模型里没有真正参与排序。
- `path` 被保存为 `loginPath`，但 `startLocalGame` 最终只启动本地记录的 `start` 文件。
- `gameFile` 参数存在于回调签名，但实际主要使用的是 `gameFiles`。

NovaGameBox 可以保留这些字段，但应该把 `downloadUrl`、`sortIndex`、`loginPath` 都纳入正式模型，避免像老客户端一样字段存在但链路断开。

## 3. PC_DAOYU 如何判断“这个目录是某个游戏”

核心判断在 `PC_DAOYU/src/GameModel/GameLauncherData.cpp`：

```text
CGameLauncherData::Update
  解析后端清单
  缓存每个 gameId 的 start/client/gameFiles

CGameLauncherData::decide(path)
  遍历所有游戏规则
  对每个游戏执行 match(path, rule)

CGameLauncherData::match(path, rule)
  对 rule.gameFiles 中每个文件做 GetFileAttributesW(path + "\\" + file)
  所有必备文件都存在，则认为该目录是这个游戏
```

也就是说，截图里的：

```json
"gamefile": ["MapleStory.exe", "WzMs.dll"]
```

含义是：

```text
如果某个目录下同时存在：
  MapleStory.exe
  WzMs.dll
则这个目录可以判定为冒险岛安装目录。
```

这是最重要的规则。NovaGameBox 应该沿用这个思想，但命名建议改成更清晰的 `requiredFiles`。

## 4. PC_DAOYU 如何添加本地游戏

老客户端有两个入口：自动扫描和用户手动添加。

### 4.1 手动添加

JS 调用：

```text
external.iggame.AddGame(callback)
```

链路：

```text
IGGame.cpp
  -> AddLocalGameReq
  -> WebReceiver::OnAddGame
  -> CDaoyuUI::OnAddGame
  -> CDaoyuManager::AddGame
  -> CWinUtility::ChooseDir
  -> m_pGameModel->insertGame(selectedPath)
  -> CLocalMachineDataManager::Insert
  -> CGameLauncherData::decide
  -> 写入 ugamedata.xml
```

`CDaoyuManager::AddGame` 会弹系统目录选择框，用户选择游戏目录后，调用 `insertGame`。如果目录匹配成功，则 `setGameShow(gameId, true)`，游戏进入本地列表。

失败原因主要有：

- 用户取消选择。
- 选择的目录不存在。
- 目录下缺少 `gamefile` 必备文件。
- 后端清单还没有支持这个游戏。
- 该游戏已经在本地库里。

### 4.2 自动扫描

JS 调用：

```text
external.iggame.Scan(onChanged, onFinish)
```

链路：

```text
IGGame.cpp
  -> ScanGameReq
  -> WebReceiver::OnScanGame
  -> CDaoyuManager::StartScan
  -> m_pGameModel->scanLocalGame
  -> CLocalGameScanner::start
  -> CLocalGameScanner::OnScan
```

`LocalGameScanner` 默认扫描：

- 当前用户桌面。
- 当前用户开始菜单。
- `C:\ProgramData\Microsoft\Windows\Start Menu\Programs`。

它会枚举这些目录下 2 层文件，遇到快捷方式时解析真实目标和工作目录，再走 `Insert` 逻辑匹配 `gamefile`。

代码里有注册表扫描函数：

```text
ScanRegGame("Software\\SNDA", "path")
ScanRegGame("Software\\shandagames", "path")
```

但在 `OnScan` 里被注释掉了。NovaGameBox 可以重新启用类似思路，但应该先用白名单注册表路径，避免误扫。

## 5. PC_DAOYU 如何保存和启动本地游戏

本地库配置在 `PC_DAOYU/src/GameModel/GameDataConfig.cpp`：

```xml
<RecentApplication>
  <Application appid="1" start="F:\盛大游戏\...\wooolII.exe" hideGame="0" />
</RecentApplication>
```

真实文件名是：

```text
ugamedata.xml
```

保存位置使用 `SDCE_FILEFLAG_DIR_SYSAPPDATA`，也就是系统 AppData 方向的用户数据目录。

启动链路在 `PC_DAOYU/src/GameModel/GameModel.cpp`：

```text
startLocalGame(gameId)
  -> 从本地库读取 start 文件完整路径
  -> 检查文件存在
  -> ShellExecuteW(NULL, "open", startFile, NULL, startPath, SW_SHOWNORMAL)
```

因此老客户端的本地库只保存了很少信息：`appid`、`start`、`hideGame`。这在当时够用，但对 NovaGameBox 不够，新的客户端应该额外保存安装目录、版本、来源、最后游玩时间、校验状态。

## 6. 老客户端值得借鉴和不建议照抄的点

值得借鉴：

- 游戏识别规则来自后端/清单，不写死在前端。
- `gamefile` 必备文件匹配简单可靠。
- 自动扫描先扫桌面/开始菜单快捷方式，性能比全盘扫描好。
- 用户可以手动选择目录补充本地游戏。
- 扫描结果会持久化，本地列表不会每次从零开始。

不建议照抄：

- `appId` 全部是数字，扩展性差；NovaGameBox 建议使用字符串 `id`，可额外保留 `legacyAppId`。
- 本地库只保存 `start`，缺少 `installPath`、版本、hash、来源等信息。
- `download_url` 和 `sort_index` 在老客户端没有真正进入业务闭环。
- `StartGame` 方法里有早期 `return E_NOTIMPL`，实际可用入口是 `Launcher`。
- `WebReceiver::OnScanGame` 的 `onChanged` 里疑似有拷贝错误：把 `strAppList` 拷到 `rsp.appStatus`，迁移时不要照抄。
- `CGameLauncherData` 有 `wstrLauncherFile`，但 `Update` 没看到对应赋值，说明老模型有历史字段残留。

## 7. NovaGameBox 推荐的新模型

NovaGameBox 应该拆成两份数据：

1. 游戏目录清单：平台支持哪些游戏，如何识别、下载、启动。
2. 本地游戏库：用户机器上实际安装了哪些游戏，安装在哪，是否显示。

推荐目录：

```text
frontend/app/data/games.json                 前端/Native 共用的内置游戏清单
asset/games/<gameId>/                        游戏图标、封面、LauncherSkin 本地资源
%APPDATA%/NovaGameBox/library.json           用户本地游戏库
%APPDATA%/NovaGameBox/settings.json          用户扫描路径、下载路径等设置
```

如果后面接管理后台，则 `games.json` 可以由后台 CMS 发布，客户端启动时拉取远程 manifest，失败时使用本地内置 fallback。

## 8. NovaGameBox 游戏 manifest 建议格式

建议使用这个结构：

```json
{
  "schemaVersion": 1,
  "games": [
    {
      "id": "mxd",
      "legacyAppId": 1,
      "name": "冒险岛",
      "category": "mmorpg",
      "enabled": true,
      "sortIndex": 2,
      "version": "1",
      "sizeText": "33.9GB",
      "downloadUrl": "https://mxd.web.sdo.com/web7/download/down.html",
      "storePage": "./pages/mxd_ingame.html",
      "assets": {
        "icon": "./asset/games/mxd/icon.png",
        "cover": "./asset/games/mxd/cover.jpg"
      },
      "launch": {
        "loginPath": "SDO\\sdologinentry.dll",
        "start": "MapleStory.exe",
        "client": "MapleStory.exe",
        "arguments": "",
        "workingDirectory": "."
      },
      "scan": {
        "requiredFiles": ["MapleStory.exe", "WzMs.dll"],
        "optionalFiles": ["SDO\\sdologinentry.dll"],
        "shortcutNames": ["冒险岛", "MapleStory", "mxd"],
        "folderHints": ["冒险岛", "MapleStory", "mxd"],
        "registry": [
          {
            "root": "HKLM",
            "key": "Software\\SNDA",
            "value": "path"
          }
        ]
      }
    }
  ]
}
```

字段说明：

| 字段 | 必填 | 用途 |
|---|---:|---|
| `id` | 是 | 新客户端主键，前端、Native、下载、启动都用它 |
| `legacyAppId` | 否 | 兼容老平台数字游戏 ID |
| `name` | 是 | 显示名 |
| `enabled` | 是 | 是否在客户端展示/扫描 |
| `sortIndex` | 否 | UI 排序 |
| `downloadUrl` | 否 | 未安装时跳转下载或创建下载任务 |
| `storePage` | 否 | iframe 页面 |
| `launch.start` | 是 | 启动入口文件，相对安装目录 |
| `launch.client` | 否 | 主进程名，用于检测运行状态 |
| `launch.loginPath` | 否 | 登录/启动组件路径，兼容 `pc_cfg.path` |
| `scan.requiredFiles` | 是 | 判断安装目录的必备文件 |
| `scan.optionalFiles` | 否 | 存在则增强置信度，不存在不判失败 |
| `scan.shortcutNames` | 否 | 扫快捷方式时的名称提示 |
| `scan.folderHints` | 否 | 扫目录时优先匹配的目录名 |
| `scan.registry` | 否 | 注册表扫描来源 |

## 9. NovaGameBox 本地库建议格式

本地库记录用户机器上的实际安装状态：

```json
{
  "schemaVersion": 1,
  "games": [
    {
      "id": "mxd",
      "installPath": "D:\\Games\\MapleStory",
      "startFile": "D:\\Games\\MapleStory\\MapleStory.exe",
      "clientFile": "D:\\Games\\MapleStory\\MapleStory.exe",
      "installed": true,
      "hidden": false,
      "source": "manual",
      "detectedBy": "requiredFiles",
      "lastScannedAt": "2026-05-16T12:00:00+08:00",
      "lastPlayedAt": null
    }
  ]
}
```

`source` 建议取值：

- `manual`：用户手动选择目录。
- `shortcut`：桌面/开始菜单快捷方式扫描得到。
- `registry`：注册表扫描得到。
- `download`：盒子自己下载安装得到。
- `imported`：从旧客户端或其他平台迁移得到。

## 10. NovaGameBox 新增游戏的标准流程

以后添加一款新游戏，按这个流程做：

### 步骤 1：确定游戏基础信息

需要收集：

- 游戏唯一 ID，例如 `mxd`。
- 游戏显示名。
- 下载地址。
- 游戏大小。
- 商店/活动 iframe 页面。
- 图标、封面、背景图。

### 步骤 2：确定启动规则

需要确认：

- 启动 exe 是哪个。
- 是否需要先走登录器、DLL 或启动器。
- 工作目录是否等于安装目录。
- 启动参数是否固定。
- 游戏主进程名是什么，用于检测运行状态。

对于冒险岛，可先按截图写：

```json
"launch": {
  "loginPath": "SDO\\sdologinentry.dll",
  "start": "MapleStory.exe",
  "client": "MapleStory.exe",
  "arguments": "",
  "workingDirectory": "."
}
```

### 步骤 3：确定扫描规则

至少提供 `requiredFiles`：

```json
"scan": {
  "requiredFiles": ["MapleStory.exe", "WzMs.dll"]
}
```

如果游戏有很常见的目录名，也补上：

```json
"folderHints": ["冒险岛", "MapleStory", "mxd"]
```

如果有注册表安装路径，再补：

```json
"registry": [
  {
    "root": "HKLM",
    "key": "Software\\SNDA",
    "value": "path"
  }
]
```

### 步骤 4：把游戏加入 manifest

短期可以加到：

```text
frontend/app/data/games.json
```

后续接后台后，由后台生成同结构 manifest。

### 步骤 5：放置资源

建议放到：

```text
asset/games/<gameId>/
  icon.png
  cover.jpg
  hero.jpg
```

构建时复制到：

```text
bin/<Configuration>/frontend/app/asset/games/<gameId>/
```

### 步骤 6：实现或更新内容页

如果是像冒险岛这样有特殊 LauncherSkin 页面，可以新增：

```text
frontend/app/pages/<gameId>_ingame.html
frontend/app/pages/<gameId>_ingame.css
frontend/app/pages/<gameId>_page.js
```

manifest 中配置：

```json
"storePage": "./pages/mxd_ingame.html"
```

### 步骤 7：扫描验证

用户点击“扫描本地游戏”时：

```text
frontend app.js
  -> window.novaNative.call("game.scan")
  -> C++ GameService::ScanInstalledGames
  -> 读取 games.json
  -> 扫描候选路径
  -> requiredFiles 全命中
  -> 写 library.json
  -> 返回 games[]
  -> 前端渲染“最近在玩/我的游戏”
```

### 步骤 8：启动验证

用户点击“启动”时：

```text
frontend app.js
  -> window.novaNative.call("game.launch", { id: "mxd" })
  -> C++ GameService::LaunchGame
  -> 从 library.json 找 installPath/startFile
  -> 校验文件存在
  -> ShellExecuteW 或 CreateProcessW 启动
  -> 更新 lastPlayedAt
```

## 11. 对当前 NovaGameBox 的落地建议

当前 NovaGameBox 已有：

- `frontend/app/app.js` 调用 `game.scan`、`game.launch`。
- `src/NovaGameBox/app/NovaGameBoxApp.cpp` 注册了 `game.scan`、`game.list`、`game.launch`。
- `src/NovaGameBox/game/GameService.cpp` 目前还是空实现。

下一步建议按这个顺序落地：

1. 新增 `frontend/app/data/games.json`，先放冒险岛一条 manifest。
2. 新增 C++ manifest 读取器，先从 `frontend/app/data/games.json` 或运行目录读取。
3. 新增 `%APPDATA%/NovaGameBox/library.json` 本地库读写。
4. 实现 `GameService::ScanInstalledGames`：
   - 扫 library 已知路径。
   - 扫桌面/开始菜单快捷方式。
   - 扫用户配置目录。
   - 按 `requiredFiles` 匹配。
5. 实现 `GameService::ListInstalledGames` 返回本地库。
6. 实现 `GameService::LaunchGame` 启动本地 `startFile`。
7. 前端“我的游戏”区从 `game.list` 和 `game.scan` 结果渲染。
8. 再考虑接游戏管理后台，把本地 `games.json` 替换成远程发布的 manifest。

## 12. 游戏管理后台与客户端的关系

管理后台不应该直接管理用户本地游戏。后台只管理“平台支持哪些游戏、如何识别、如何下载、如何启动”。

后台负责：

- 游戏基础信息。
- 图标、封面、商店页、新闻页。
- 下载地址。
- 启动规则。
- 扫描规则。
- 版本、补丁、hash。
- 排序、上下架、灰度。

客户端负责：

- 拉取 manifest。
- 本地扫描。
- 本地库持久化。
- 启动游戏。
- 下载/更新任务执行。
- UI 展示。

这样设计以后，新增游戏不需要改客户端代码，只需要后台新增一条 manifest 并发布。客户端如果暂时没有后台，就先用本地 `games.json` 模拟后台发布结果。

