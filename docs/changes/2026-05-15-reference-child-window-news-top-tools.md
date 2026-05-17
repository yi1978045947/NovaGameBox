# 2026-05-15 子窗口、新闻区对齐与顶部工具提示

## 背景

根据当前界面反馈，冒险岛主 iframe 内继续打开外部内容时不应替换主页面，需要进入壳内风格化子窗口；新闻轮播右侧文字偏大并出现底部裁切；顶部工具区需要更接近 WeGame 的 hover 提示交互。

## 改动

- 新增壳内 `reference-window` 子窗口，iframe 内点击公告、活动、注册等外链时加载到子窗口 iframe 中，主冒险岛页面保持不变。
- 子窗口提供刷新、外部打开、关闭按钮，并使用暗色标题栏、遮罩、圆角边框和内容 iframe。
- CEF 新增 `OnBeforePopup` 处理，拦截 `target=_blank` / 新窗口链接并转发给前端 `NovaGameBox.openReferenceChild`，避免系统弹出新窗口。
- 压缩冒险岛新闻面板的字号、tab 间距、分隔线间距和列表行高，避免底部新闻日期被裁切。
- 顶部右侧工具改为社交、消息盒子、下载管理器、账号、设置，并为这些按钮和窗口控制按钮增加 WeGame 式黑色 hover 提示。
- 前端契约测试新增子窗口、popup 拦截、新闻区尺寸和顶部 hover 提示覆盖。

## 验证

- `npm test`：29 个测试全部通过。
- `MSBuild NovaGameBox.sln /p:Configuration=Debug /p:Platform=Win32`：成功，0 错误，1 个既有 `MSB8028` 警告。
- `MSBuild NovaGameBox.sln /p:Configuration=Release /p:Platform=Win32`：成功，0 警告，0 错误。

## 注意

- Debug 构建前发现多个 `bin/Debug/NovaGameBox.exe` 正在运行并锁定输出文件，已结束这些 Debug 进程后重新构建。
