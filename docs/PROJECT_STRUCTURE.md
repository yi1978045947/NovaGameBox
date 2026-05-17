# NovaGameBox Project Structure

这份文档约定工程目录的职责，后面加代码时优先按这里放置，避免根目录继续变乱。

## 根目录

```text
NovaGameBox/
  NovaGameBox.sln       Visual Studio 解决方案入口
  README.md             工程概览和启动方式
  .gitignore            本地构建产物、临时文件、归档文件忽略规则
  src/                  C++ 客户端源码
  frontend/             盒子内嵌前端页面、脚本和测试
  asset/                运行时页面使用的本地 LauncherSkin 资源源目录
  CefProject/           CEF 109 32 位工程与 wrapper 项目
  docs/                 设计文档、变更记录、项目说明
  tools/                本地辅助工具，不参与主程序构建
  artifacts/            本地归档和大文件素材，不参与主程序构建
  bin/                  Visual Studio 输出目录，构建生成
  obj/                  Visual Studio 中间目录，构建生成
```

## C++ 源码

`src/NovaGameBox/` 是主客户端工程：

- `app/`：应用入口、主窗口生命周期、原生命令分发。
- `bridge/`：JS 到 C++ 的 NativeBridge 通信层。
- `cef/`：CEF 初始化、浏览器宿主、消息循环相关代码。
- `login/`：登录 SDK 适配层和登录状态回调。
- `resources/`：程序图标、资源脚本等 Win32 资源。

新增 C++ 功能时，先判断属于窗口/应用、桥接协议、CEF 宿主、登录适配还是资源配置，再放进对应目录。不要把业务逻辑直接堆到入口文件里。

## 前端

`frontend/app/` 是当前 CEF 运行时页面：

- `index.html`：盒子主界面入口。
- `app.js`：主界面状态、导航、下载按钮、弹窗等交互。
- `native_bridge.js`：前端调用 C++ 的统一封装。
- `data/games.json`：客户端内置游戏 manifest，用于扫描、列表和启动规则。
- `pages/`：iframe 中的游戏页，例如冒险岛 `mxd_ingame.html`。
- `asset/`：构建后复制到运行目录的资源副本。

`frontend/tests/` 放前端契约测试。修改页面布局、NativeBridge 协议、iframe 行为后，优先补或更新这里的测试。

新增游戏的具体步骤见 `docs/NovaGameBox新增游戏操作手册.md`。

## 资源

`asset/` 是当前 LauncherSkin 资源源目录。PostBuild 会把它复制到：

```text
bin/<Configuration>/frontend/app/asset/
```

页面引用的是运行时副本，所以改资源时应修改 `asset/` 源目录，再重新构建或运行同步脚本。

## 第三方 CEF

`CefProject/` 当前被 `NovaGameBox.sln` 和 `src/NovaGameBox/NovaGameBox.vcxproj` 直接引用。这个目录暂时不要随意改名或移动。

如果后续要迁移到 `third_party/cef/`，需要同时更新：

- `NovaGameBox.sln`
- `src/NovaGameBox/NovaGameBox.vcxproj`
- CEF wrapper 项目内的生成路径和 ProjectReference
- PostBuild 中复制 CEF Debug/Resources 的路径

## 本地杂项

`tools/` 放类似 `VerEdit.exe` 的辅助工具。

`artifacts/` 放不参与构建的大文件和归档：

- `artifacts/archive/`：本地压缩包备份。
- `artifacts/media/`：独立视频素材或临时参考媒体。

这些目录默认不进版本控制，避免仓库被大文件拖慢。
