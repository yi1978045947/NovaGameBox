# NovaGameBox 新增游戏操作手册

NovaGameBox 现在已经接入本地 manifest 扫描链路。新增游戏时，优先改 manifest，不要把游戏写死到前端 HTML 或 C++ 里。

## 1. 游戏清单位置

当前内置游戏清单：

```text
frontend/app/data/games.json
```

构建后会复制到：

```text
bin/<Configuration>/frontend/app/data/games.json
```

C++ `GameService` 运行时从 exe 同级目录读取这份文件：

```text
<exeDir>/frontend/app/data/games.json
```

## 2. 本地游戏库位置

扫描到的本地游戏会保存到：

```text
%APPDATA%/NovaGameBox/library.json
```

这里记录用户机器上的真实安装路径、启动文件、扫描来源和最后游玩时间。这个文件是用户本地状态，不应该提交到仓库。

## 3. 新增游戏步骤

### 步骤 1：在 `games.json` 里新增一条游戏

最小结构如下：

```json
{
  "id": "mxd",
  "legacyAppId": 1,
  "name": "冒险岛",
  "iconText": "岛",
  "category": "mmorpg",
  "enabled": true,
  "sortIndex": 2,
  "version": "1",
  "sizeText": "33.9GB",
  "downloadUrl": "https://mxd.web.sdo.com/web7/download/down.html",
  "storePage": "./pages/mxd_ingame.html",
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
    "folderHints": ["冒险岛", "MapleStory", "mxd"]
  }
}
```

### 步骤 2：确认 `requiredFiles`

`requiredFiles` 是扫描能否成功的核心规则。客户端会判断候选目录下是否同时存在这些文件。

例如冒险岛：

```text
D:/Games/MapleStory/MapleStory.exe
D:/Games/MapleStory/WzMs.dll
```

两个都存在才会识别为 `mxd`。

### 步骤 3：确认启动文件

`launch.start` 是最终启动入口。扫描成功后，客户端会把：

```text
installPath + launch.start
```

保存成 `startFile`，点击启动时通过 `ShellExecuteW` 打开。

### 步骤 4：运行测试和构建

```powershell
cd frontend
npm.cmd test
```

再构建：

```powershell
MSBuild.exe NovaGameBox.sln /t:Build /p:Configuration=Debug /p:Platform=Win32
```

## 4. 当前扫描来源

`GameService::ScanInstalledGames` 当前会扫描：

- `game.scan` 参数中的 `path`、`root`、`installPath`、`roots`。
- 已保存的 `%APPDATA%/NovaGameBox/library.json` 路径。
- 当前用户桌面快捷方式。
- 当前用户开始菜单快捷方式。
- 公共开始菜单快捷方式。
- 部分盛大相关注册表路径。
- 常见磁盘根目录、`Games`、`Downloads`、`Download`、`feishudownload`、`盛大游戏`、`SDO`、`下载` 下的 `folderHints`。

不会做全盘深度扫描，避免卡顿。

识别是否为某个游戏时，不看前端 demo 数据，只看 `games.json` 中该游戏的 `scan.requiredFiles`。候选目录里必须同时存在这些文件，才会被写入本地游戏库。例如冒险岛需要：

```text
MapleStory.exe
WzMs.dll
```

## 5. 客户端添加入口

主界面左侧“我的游戏”旁边的 `+` 会打开“添加本地游戏”弹窗：

- 打开弹窗时调用 `game.scan`，展示自动扫描到的本地游戏。
- “手动继续添加”调用 `game.add`，由 C++ 打开目录选择框，用户选择游戏安装目录后按 manifest 规则识别。
- “添加以上游戏”会回到“我的游戏”面板。当前 `game.scan` 和 `game.add` 都会把识别到的游戏合并写入 `%APPDATA%/NovaGameBox/library.json`。

手动添加也支持传入路径，方便以后后台、调试工具或自动化脚本调用：

```js
window.novaNative.call("game.add", { path: "D:/Games/MapleStory" });
```

## 6. 前端返回数据

`game.scan`、`game.add` 和 `game.list` 会返回：

```json
{
  "games": [
    {
      "id": "mxd",
      "name": "冒险岛",
      "icon": "岛",
      "status": "已安装 · 可启动",
      "installed": true,
      "downloadUrl": "https://mxd.web.sdo.com/web7/download/down.html",
      "storePage": "./pages/mxd_ingame.html",
      "installPath": "D:\\Games\\MapleStory",
      "startFile": "D:\\Games\\MapleStory\\MapleStory.exe"
    }
  ],
  "source": "local-scan"
}
```

前端 `app.js` 会把 `games[]` 渲染到“最近在玩”和“我的游戏”。

## 7. 后台接入方向

后续如果做游戏管理后台，后台只需要发布同结构 manifest。客户端启动时可以先拉远程 manifest，失败时使用 `frontend/app/data/games.json` 作为 fallback。

后台不需要保存用户本地安装路径；用户本地路径只属于客户端的 `library.json`。
