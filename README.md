# NovaGameBox

NovaGameBox 是一个面向 WeGame 类产品形态的 Win32 游戏盒子客户端 Demo。当前工程重点是把原生宿主、CEF 页面、登录 SDK、NativeBridge 和游戏页资源拆清楚，方便继续扩展。

## 打开方式

使用 Visual Studio 2019 打开：

```text
NovaGameBox.sln
```

推荐配置：

```text
Debug | Win32
```

## 主要目录

- `src/`：C++ 主程序、CEF 宿主、登录适配、NativeBridge。
- `frontend/`：盒子 UI、iframe 游戏页、前端测试。
- `asset/`：LauncherSkin 本地资源源目录，构建后复制到运行目录。
- `CefProject/`：CEF 109 32 位工程和 `libcef_dll_wrapper`。
- `docs/`：项目设计、变更记录和目录说明。
- `tools/`：本地辅助工具。
- `artifacts/`：本地归档和大文件素材，不参与构建。

更多目录约定见 `docs/PROJECT_STRUCTURE.md`。

## 常用命令

前端测试：

```powershell
cd frontend
npm.cmd test
```

同步前端运行时资源：

```powershell
cd frontend
npm.cmd run sync:runtime
```
