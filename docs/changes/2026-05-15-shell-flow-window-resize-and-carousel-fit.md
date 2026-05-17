# 2026-05-15 启动流程、窗口缩放与轮播比例修正

## 背景

用户反馈上一轮改动误伤了启动更新/登录流程，冒险岛 iframe 轮播图被放大，默认窗口偏小，最近在玩不应写死，最大化后内容发糊，顶部按钮在当前宽度下放不下。

## 改动

- 恢复启动更新页为默认入口，更新检查完成后进入登录页，登录成功后再进入首页。
- 冒险岛 iframe 的 LauncherSkin 缩放从 cover 改回 contain，保持 1280x730 原始舞台比例，避免轮播图跟随整体过度放大。
- iframe 背景增加 cover 铺底，舞台保持比例时不再显得黑边突兀；轮播图改为 `object-fit: cover`，减少素材尺寸不一致导致的拉伸。
- 主窗口默认尺寸从 1280x760 调整为 1600x900，并按系统工作区自动夹紧，避免小屏幕越界。
- 处理最大化/还原时的 CEF 和 D3D 尺寸同步：`WM_SIZE` 会同步 resize swap chain、CEF view，并触发 CEF 重新绘制，避免旧帧被系统拉伸造成发糊。
- 顶部栏改为可收缩布局，搜索框、导航、图标按钮在 1500px 以下会自动压缩尺寸。
- “最近在玩”只使用运行时扫描/原生返回的数据，不再从 demo 游戏列表兜底写死；游戏库仍保留 demo 兜底用于占位展示。

## 验证

- `npm test`：25 个前端/壳层契约测试全部通过。
- `MSBuild.exe .\NovaGameBox.sln /p:Configuration=Debug /p:Platform=Win32 /m`：Debug Win32 生成成功，0 个错误；仍有既有 `MSB8028` CEF wrapper 中间目录共享警告。
- `MSBuild.exe .\NovaGameBox.sln /p:Configuration=Release /p:Platform=Win32 /m`：Release Win32 生成成功，0 个错误、0 个警告。
