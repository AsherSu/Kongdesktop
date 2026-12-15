# Windows 灵动岛

入口是桌面美化页的独立卡片，默认关闭，不依赖 Dock。

## 结构

- `core/dynamic_island/island_model.*`：媒体快照与专注计时。
- `core/dynamic_island/compact_widgets.h`：左右小组件稳定 ID。
- `platform/windows/dynamic_island/island_window.*`：独立 HWND、动画、音乐/提醒展开态、输入与材质。
- `platform/windows/dynamic_island/compact_widgets.*`：收缩态真实读取和绘制；当前页面提供 30 个选项，旧文件暂存 ID 18 保留但不再开放。
- `apps/shell/dynamic_island_session.*`：生命周期、保存/失败回退和共享天气数据申请。
- `ui/dynamic-island.*`、`ui/compact-widgets.js`：设置、左右选择与原生预览。

## Codex 任务提醒

Windows 原生版使用 [Codex Hooks](https://developers.openai.com/codex/hooks/)。主程序、`KongdesktopCodexBridge.exe` 和 `Set-CodexIslandHooks.ps1` 位于同一个构建或安装目录，切换目录后请重新配置。使用具有相同 Windows 权限级别的 Codex 和 Kongdesktop。

1. 启动同目录的 `KongdesktopShell.exe`，开启灵动岛，在「实时通知 → 消息通知」中开启「Codex 任务」。默认关闭。
2. 在该目录打开 PowerShell，执行以下命令给指定项目安装 Hooks。已有配置的项目可跳过这一步。将路径换成项目根目录下的 `.codex`。

```powershell
.\Set-CodexIslandHooks.ps1 -CodexHome 'E:\projects\Kongdesktop\.codex'
```

3. 在 Codex 桌面端「设置 → Hooks」或 CLI 的 `/hooks` 中审查这五个指向本机桥接程序的命令。Codex 需要用户信任后才会调用。可在项目中新开对话进行测试，完成前切到其他应用。
4. 执行 `.\Set-CodexIslandHooks.ps1 -TestConnection` 可向已开启的灵动岛发送两秒的模拟任务，单独检查桥接程序与窗口之间的通信。这一步不检查 Codex 信任状态。
5. 执行 `.\Set-CodexIslandHooks.ps1 -Remove -CodexHome 'E:\projects\Kongdesktop\.codex'` 移除本项目的桥接命令。卸载应用前请先移除。省略 `-CodexHome` 会操作用户级配置，避免在两个范围重复安装。脚本修改已有文件前会保留备份，不改动 `config.toml`。

### 行为与限制

- `UserPromptSubmit` 开始计时，`PermissionRequest` 提示权限请求，`PostToolUse` 恢复执行状态，`Stop` 提示新回复，`Interrupt` 标记中断。用户仍在 Codex 中审批。按会话和轮次去重，忽略子代理事件。其他 Stop Hook 要求继续执行时，首个 Stop 可能提前提示。
- 主胶囊右侧按任务来源排列独立圆形按钮，整个组合居中。多个 Codex 任务合用一个按钮。点击圆形按钮展开任务视图，蓝色旋转表示执行中，橙色表示权限请求，绿色表示有新回复。圆环跟随灵动岛自动隐藏。「任务」打开分页列表，点击行可查看该轮详情。任务开始时自动展开 2.5 秒，收到回复或中断时展开 4 秒，悬停可延长显示。权限请求和继续执行只更新状态。「稍后查看」保留未读，「标为已读」清除本轮角标。「返回 Codex」「前往确认」「查看回复」尝试切回已打开的 Codex 桌面应用。多窗口时不保证定位到具体对话。默认在 Codex 位于前台时也弹出提醒。开启「Codex 前台免打扰」后，前台仅保留右侧圆环和未读提示。Dock 角标显示等待、未读或执行状态。
- 桥接程序读取标准输入，仅通过 Windows 本地窗口消息传递轮次散列、项目目录名和事件类型。无网络服务。最多保留 32 条内存记录，活跃任务六小时无状态变更、结束任务一天后过期。关闭功能或退出程序清空，离线期间不会补发。
- 桥接程序无接收端时正常退出。手工排查时确认 Hooks 指向正在运行的构建目录，应用已启用开关，未被全屏或锁屏抑制。检查 Codex 桌面端或 CLI 的 Hook 日志，旧版本缺少轮次 ID 时事件会被忽略。

原生测试命令为 `kongdesktop-dynamic-island-test.exe --codex-hooks-only`。

## 微信消息摘要

在「实时通知 → 消息通知」中同时打开「微信提醒」和「显示微信消息摘要」。摘要默认关闭，旧版的消息摘要开关只控制 QQ。

开启时先记录微信会话列表的未读项指纹。收到微信任务栏闪烁信号后，通过 Windows UI Automation 读取微信主窗口会话列表的前 32 项。仅在本次和上次读取之间有一条符合时间条件的新未读摘要时显示会话名称和摘要。群聊发送人取决于微信提供的摘要。免打扰、时间过早、格式不明或无法区分的消息不展示内容。窗口切换、读取失败后首次恢复或同时收到多条消息时，可能只显示普通提醒。没有闪烁信号时不会触发。

不打开聊天、不切换窗口、不滚动会话列表。通知历史只记「微信提醒」，不保存会话名或正文。

## Kongdesktop 消息

灵动岛开启时，每分钟检查 `https://static.lumedesktop.com/lume/dynamic-island/messages.json`。消息只含标题、正文和过期时间，使用随客户端安装的 Kongdesktop 图标显示。内容以纯文本绘制，不支持脚本或远程链接。相同消息 ID 只展示一次，已显示的 ID 保存在灵动岛设置旁的状态文件中。

服务器文件格式如下。`expiresAt` 使用 UTC Unix 秒，发布新消息时使用新的 ID。没有待发布内容时将 `message` 设为 `null`。

```json
{
  "version": 1,
  "message": {
    "id": "20261210-001",
    "title": "Kongdesktop 消息",
    "body": "这里是通知正文。",
    "expiresAt": 1796947200
  }
}
```

## 交互

- 收缩态左右可独立选择时间、系统或天气信息。文件暂存选项已移除，旧配置读入时按“不显示”处理，下一次保存时写为 `none`。
- 原先的日历、待办、天气、性能展开页已移除。只有媒体播放和待办提醒有展开态；滚轮只在当前可用的展开态之间切换。没有媒体和提醒时，点击或滚轮不会打开空页。
- 点击普通收缩组件切换展开态；管理页通过明确的设置菜单打开。
- 待办提醒保留 9 秒通知及点击打开待办、查看本次提醒列表的行为。

## 资源与验证

- 天气 worker 仅在选择天气收缩组件或设置预览运行时申请共享数据；性能采样仅在选择网速/CPU/内存相关组件或设置预览运行时启用。关闭预览或取消选择后释放。
- 动画只在过渡期间运行；播放频谱 80ms 重绘只在实际可见时运行。关闭释放 HWND、钩子、定时器、位图、画布和玻璃。
- `kongdesktop-dynamic-island-test` 覆盖原生点击、滚轮、左右选择、天气和性能资源启停、提醒、保存回退及预览；`kongdesktop-desktop-dynamic-island-test` 覆盖真实管理页协议。
