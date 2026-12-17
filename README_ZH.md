<div align="center">
  <img src="docs/images/crossdesk-banner.svg" width="420" alt="CrossDesk 横幅" />
  <h1>CrossDesk Direct IP</h1>
  <p>CrossDesk 的 IP 直连分支 — 无云服务、无中继、无自托管服务端、无官方自动更新。</p>
  <p><a href="https://github.com/eivgogo/CrossDesk-Direct-IP/releases">下载客户端</a> · <a href="#build">构建指南</a> · <a href="#differences">与上游的差异</a> · <a href="README.md">English</a> · <a href="README_RU.md">Русский</a> · <a href="README_JA.md">日本語</a></p>
</div>

> **非官方分支，仅 IP 直连。** 本仓库已更名为 **CrossDesk Direct IP**，以明确与上游的区别。设备 ID、自托管服务器、TURN 中继、HTTP 代理、CLI/MCP/Web 的 ID 接入和官方自动更新均已移除，仅保留桌面与移动端的 IP 直连。下方部分通用文档可能仍描述上游功能，以本说明、[差异表](#differences)和设置界面为准。

<div align="center">

[![Platforms](https://img.shields.io/badge/platform-Windows%20%7C%20macOS%20%7C%20Linux%20%7C%20iOS%20%7C%20Android%20%7C%20HarmonyOS-blue?style=flat)](#download)

[![Clients](https://img.shields.io/badge/client-Desktop%20%7C%20Mobile-2ea44f?style=flat)](#download)

[![Release](https://img.shields.io/github/v/release/eivgogo/CrossDesk-Direct-IP?style=flat)](https://github.com/eivgogo/CrossDesk-Direct-IP/releases)
[![License: GPL v3](https://img.shields.io/badge/license-GPL--3.0-blue?style=flat)](LICENSE)

</div>





## 项目简介

CrossDesk Direct IP 是 [CrossDesk](https://github.com/kunkundi/crossdesk) 的非官方分支。上游是一个基于 [MiniRTC](https://github.com/kunkundi/minirtc) 的轻量跨平台远程桌面；本分支保留桌面端与移动端、桌面墙、文件传输和可信设备，并移除所有依赖他人服务器的功能。

<a id="differences"></a>

## 与上游的差异

| 方面 | 上游 CrossDesk | CrossDesk Direct IP |
| --- | --- | --- |
| 连接方式 | 通过信令服务器使用设备 ID，或 IP 直连 | **仅 IP 直连**（局域网、VPN、公网 IP） |
| 自托管服务器 | 支持 | **已移除** |
| TURN 中继与 HTTP 代理 | 支持 | **已移除** |
| Web 客户端、CLI、MCP | 设备 ID 接入 | **已移除** |
| 更新 | 官方检查更新与自动更新 | **从 Releases 手动下载** |
| CI | 推送和标签触发 | **仅手动 `workflow_dispatch`** |
| 发布签名 | SignPath 与 Apple 证书 | **未签名构建** |

其余部分——编码、桌面墙、文件传输、可信设备和无人值守——与上游一致。

[主要功能](#features) · [与上游的差异](#differences) · [下载与平台支持](#download) · [构建指南](#build) · [快速连接](#quick-start) · [IP 直连](#lan-direct) · [可信设备](#trusted-devices) · [界面预览](#preview) · [使用指南](docs/USER_GUIDE.md) · [文档导航](docs/README.md) · [文档与反馈](#development)

<a id="features"></a>

## 主要功能

- **跨平台远控：** Windows、macOS、Linux 桌面互控，原生 iOS / Android / 鸿蒙移动端可作为控制端；鸿蒙 PC 与移动端处于开发阶段。
- **局域网 IP 直连：** 桌面客户端和 Android、iOS、鸿蒙移动端可通过 IP、端口和六位密码连接电脑，无需云端信令服务；支持独立端口、记住密码和近期设备。
- **内嵌 Tailscale（可选）：** 桌面端可在设置中启用自带的 tsnet 用户态节点，填写主机名和 auth-key 即可让两台电脑加入同一 tailnet 并打洞直连；无需安装 Tailscale 客户端或创建 TUN 虚拟网卡，详见 [内嵌 Tailscale](docs/TAILSCALE.md)。
- **终端主控：** 已移除。本分支不再支持通过设备 ID 连接。
- **桌面墙：** 多设备实时预览、分组、放大操控、群控和批量文件分发。
- **画面与声音：** 桌面端默认在两端支持时优先使用 H.265，否则使用 H.264。也可手动选择 H.264 或 AV1。Windows 和启用 CUDA 的 Linux x86-64 可在兼容硬件上使用 AV1 硬编和硬解，支持的 Mac 可硬解 AV1。具备 HEVC 硬解能力的原生移动端可接收 H.265。会话中可开关远端声音、切换画质和远端显示器分辨率，支持高帧率的被控端最高可选 144 FPS。
- **日常协作：** 多显示器切换、键鼠与组合键、文本剪贴板；双栏文件浏览支持目录导航、文件与文件夹双向传输、拖放和任务管理。
- **Agent / MCP：** 已移除。本分支不再提供 ID 接入的 MCP 远程连接。
- **可信设备：** 桌面端可选开启可信设备限制，在连接密码之外校验设备身份；支持复制、粘贴配对信息，提前添加允许访问本机的设备。
- **部署与运维：** 仅 IP 直连；不包含设备 ID、自托管服务器、TURN 中继、HTTP 代理或官方自动更新；支持 SRTP 媒体加密和 Windows 登录前远控。

<a id="download"></a>

## 下载与平台支持

从 [Releases 页面](https://github.com/eivgogo/CrossDesk-Direct-IP/releases) 下载与你的系统和 CPU 架构匹配的安装包。安装包由本仓库的 GitHub Actions 构建，未签名、未公证，macOS 和 Windows 首次运行会有系统安全提示。

| 平台 | 支持范围与安装要求 |
| --- | --- |
| Windows | **控制 / 被控**；Windows 10+，x64 和 x86 均支持安装版和便携版。[构建说明](docs/BUILD.md#windows) |
| macOS | **控制 / 被控**；macOS 14.0+；按 Intel / Apple Silicon 选择 x64 / arm64 `.pkg` |
| Linux | **控制 / 被控**；Ubuntu 20.04+、glibc 2.31 基线；amd64 / arm64 `.deb` |
| iOS / iPadOS | **仅控制**；从 [App Store](https://apps.apple.com/app/id6828859211) 安装，商店版系统要求以页面为准；当前源码目标为 iOS 16.0+，也可自行构建签名 |
| Android | **仅控制**；Android 8.0+，arm64；下载已签名 APK 安装，或自行构建 |
| 鸿蒙 PC（开发版） | **控制 / 被控**；API 26，arm64；使用 DevEco 构建并签名 HAP，仍在进行真机验收 |
| 鸿蒙手机 / 平板（开发版） | **仅控制**；API 20+，arm64；使用 DevEco 构建并签名 HAP，仍在进行真机验收 |
| Web | 已移除；本分支不提供 Web 客户端 ID 接入 |
| 终端 CLI（开发版） | 已移除；本分支不提供设备 ID 接入 |
| MCP（开发版） | 已移除；本分支不提供设备 ID 接入 |

请按下载页面选择与你的系统和芯片匹配的安装包。开发版功能可能尚未包含在已发布安装包中，具体以对应 Release 说明为准。

- **Linux：** 已有桌面选普通版 `crossdesk-linux-…deb`；本分支仅支持 IP 直连，Linux 无头模式不可用。安装与启动方法见 [使用指南](docs/USER_GUIDE.md#installation)。
- **macOS：** 首次运行时按提示授予屏幕录制及辅助功能权限；前者用于桌面采集，后者用于远程键鼠输入。[权限说明](docs/USER_GUIDE.md#installation)
- **iOS：** 优先从 [App Store](https://apps.apple.com/app/id6828859211) 安装；GitHub 的未签名产物仍需自行签名，步骤见 [iOS 构建说明](apps/ios/README.md)。鸿蒙需使用 DevEco 构建并签名，见 [鸿蒙说明](apps/harmony/README.md)。

<a id="build"></a>

## 构建指南

桌面客户端使用 Xmake 构建。准备 Git、Xmake 3.1.1 或更新版本，并按对应平台安装编译工具链与依赖，然后获取源码及子模块：

```bash
git clone --recurse-submodules https://github.com/eivgogo/CrossDesk-Direct-IP.git
cd CrossDesk-Direct-IP
```

- **桌面客户端：** 按 [Windows](docs/BUILD.md#windows)、[macOS](docs/BUILD.md#macos) 或 [Linux](docs/BUILD.md#linux) 的步骤配置、编译和运行；打包、签名与 CI 配置见 [完整构建指南](docs/BUILD.md)。
- **移动端与鸿蒙：** [iOS / iPadOS](apps/ios/README.md)、[Android](apps/android/README.md)、[鸿蒙手机 / 平板](apps/harmony/README.md)、[鸿蒙 PC](apps/harmony/desktop-port/README.md)。
- **终端与集成：** [CLI 构建与运行](apps/cli/README.md)、[MCP 构建与集成](apps/mcp/DEVELOPMENT.md)。

<a id="quick-start"></a>

## 快速连接

### 设备 ID 连接（已移除）

本分支已彻底移除设备 ID、自托管服务器、TURN 中继和 Web 客户端 ID 接入。请使用下方的 IP 直连；连接失败、黑屏或无法操作键鼠时见 [常见问题](docs/FAQ.md)。

<a id="lan-direct"></a>

### 通过局域网 IP 直连（默认）

本分支只提供 IP 直连，不需要信令服务器或中继。手机或平板可在首页的 **设备 ID、IP 或域名** 中粘贴被控电脑显示的地址，再输入电脑的 **IP 直连密码**。桌面端操作如下。

1. **无需切换模式。** 设置中只保留 IP 直连选项，启动后直接显示 IP 连接界面。
2. **填写地址。** 在控制端输入被控电脑显示的 `IP:端口`，例如 `192.168.1.20:52888` 或 `[2001:db8::20]:52888`，点击“连接”。只输入 IP 时使用默认端口 **52888**；请以对方界面显示的实际端口为准。
3. **输入密码。** 输入被控电脑在 IP 直连模式下显示的 **6 位英文字母或数字密码**，可勾选“记住密码”。切换模式时，“近期连接”同步切换为对应模式的设备记录。

控制端和被控电脑需要在局域网或 VPN 内可互相访问；网络可以有外网，也可以没有外网，直连会话不依赖任何云端服务。主窗口可直接切换本机 IP、修改端口和密码，默认开启所有 IP 接口监听，支持 IPv4 和 IPv6，支持通过 VPN 等接口连接，可在设置的“网络连接”中调整。详见 [IP 直连使用指南](docs/USER_GUIDE.md#lan-direct)。

<a id="trusted-devices"></a>

### 仅允许可信设备连接（可选）

桌面端的可信设备限制**默认关闭**，适用于 IP 直连。开启后，控制端仍需通过原有密码验证，并持有可信名单中设备的配对私钥；仅知道地址和密码不能通过这项限制。

1. **在控制端复制配对信息。** 打开 **设置 → 常规 → 隐私保护 → 管理可信设备**，在 **本机配对信息** 中点击 **复制配对信息**。
2. **在被控端添加控制端。** 打开同一管理界面，将收到的信息粘贴到 **添加可信设备** 输入框，点击 **添加** 即可加入，无需再次确认，也无需先建立远程连接。
3. **在被控端开启限制。** 返回设置，勾选 **仅允许可信设备控制** 并保存。之后照常通过 ID 或 IP 发起连接、验证密码。

配对信息只包含公钥、设备名称和 ID，不含私钥或密码，应通过可信渠道传递。添加后可点击 **查看指纹** 与控制端核对；也允许添加本机，同一公钥不会重复加入。信任是单向的，如需互相控制，应在双方分别添加对方。

添加和移除会立即保存；开启限制时，**移除信任** 会断开对应设备的会话，名单为空则拒绝所有控制端。也可以从管理界面的已连接设备中添加完成身份验证的控制端。

**兼容范围：** 使用支持配对的新版桌面端、iOS、Android 或鸿蒙移动端。手机和平板从“设置 → 本机配对信息”复制配对信息，再添加到被控电脑。旧客户端、当前终端 CLI 和 MCP 无法连接开启此限制的被控端。

重装、清除应用数据或迁移电脑前，请先查看 [身份备份与迁移](docs/CONNECTIONS.md#backup)。仅保存 ID 和密码不足以恢复已绑定的桌面身份；更换设备身份后需要重新配对。

<a id="preview"></a>

## 界面预览

### 桌面客户端

本机凭据、远程连接和近期设备集中在主窗口，左上角提供桌面墙入口。

<p align="center">
  <img src="docs/images/desktop-main-zh.png" width="800" alt="CrossDesk IP 直连模式：本机地址、远程连接入口和近期设备" />
</p>

### IP 直连模式

切换本机 IP、修改端口与密码，通过对方地址连接；下方展示独立的局域网近期设备。

<p align="center">
  <img src="docs/images/desktop-lan-zh.png" width="800" alt="CrossDesk IP 直连模式：本机 IP 和端口编辑入口、六位密码、远端地址输入和局域网近期设备" />
</p>

<a id="deskhub"></a>

### 桌面墙（DeskHub）

点击 **添加 → 通过 IP 添加** 将设备加入桌面墙。局域网设备填写地址和 IP 直连密码即可。按分组查看设备，点击画面可放大并接管操控，也可批量连接、静音或分发文件。

<p align="center">
  <img src="docs/images/desktop-deskhub-zh.png" width="960" alt="DeskHub 桌面墙：六台设备的远程画面与管理工具栏" />
</p>

群控会向所有已连接设备发送输入；关闭桌面墙会断开全部远程连接。操作范围与详细用法见 [桌面墙使用指南](docs/USER_GUIDE.md#deskhub)。

### 双栏文件传输

在会话工具栏打开文件传输，同时浏览本机与远端目录，选择文件或文件夹后发送，也可在两栏之间拖放；任务列表显示进度并支持取消未完成任务。远端目录浏览需要兼容的被控端。

<p align="center">
  <img src="docs/images/desktop-files-zh.png" width="960" alt="双栏文件传输：本机与远端路径、文件列表、发送按钮和任务列表" />
</p>

<a id="session"></a>
<a id="settings"></a>

## 会话操作与设置

远程会话支持显示器切换、画质与帧率调整、声音、文本剪贴板同步和双向文件传输。工具栏还可查看网络状态、控制隐私屏；桌面设置中可配置 IP 监听、可信设备限制、编码、最小化时暂停视频及桌面墙画面预算。

被控端为 Windows、macOS 或 Linux X11 时，可在 **画面设置 → 分辨率** 中选择当前显示器支持的模式，无需重连。桌面和原生移动端会记住远端确认成功的选择，重连时在仍受支持的情况下重新应用；最后一个控制端断开后，被控端恢复本轮连接首次调整前的显示模式。Linux 需要 X11 采集和 RandR，Wayland / XWayland 暂不支持此项调整。

<p align="center">
  <img src="docs/images/desktop-stream-video-settings-zh.png" width="960" alt="会话画面设置：质量、帧率、远端显示器分辨率和画面偏好" />
</p>

- [会话操作](docs/USER_GUIDE.md#session)：工具栏、文本剪贴板、文件保存和隐私屏。
- [客户端设置与更新](docs/USER_GUIDE.md#settings)：常规设置、桌面墙传输及手动更新。
- [桌面墙使用说明](docs/deskhub.md)：整理设备、群控、批量传文件及降低带宽占用。

<a id="cli"></a>

## 终端客户端 CLI（已移除）

本分支已移除设备 ID 和自托管信令，CLI 无法建立远程连接。

<a id="mcp"></a>

## Agent 与 MCP（已移除）

本分支已移除设备 ID 和自托管信令，MCP 无法建立远程连接。

## 移动端与鸿蒙

iOS、Android 和鸿蒙手机或平板的会话悬浮菜单提供 **原生触控**。被控端支持时，可用双指直接缩放远端应用中的地图或图片。**游戏模式** 提供可自定义的摇杆和动作键。适用条件和切换方法见 [手机和平板的触控方式](docs/USER_GUIDE.md#mobile-input)。

<a id="ios"></a>

### iOS / iPadOS

可从 [App Store](https://apps.apple.com/app/id6828859211) 安装原生控制端，支持触控与虚拟鼠标、多显示器、远端音频、文件收发和文本剪贴板。悬浮菜单的“剪贴板”按钮可主动发送本机文本，单次上限为 128 KiB；画面设置可调整受支持的远端显示器分辨率，并记住已确认的选择。iPhone / iPad 当前不能作为被控桌面，应用内更新检查指向 App Store。

[使用说明](docs/USER_GUIDE.md#ios) · [构建与签名](apps/ios/README.md)

<a id="android"></a>

### Android

原生控制端支持触控与外接键鼠、多屏切换、文件收发、文本剪贴板和画面设置。切换应用时优先通过画中画保持会话；不支持画中画时尝试通过后台通知保留连接。悬浮菜单可开关电脑的隐私屏。Android 手机和平板当前不能作为被控端。

[使用说明](docs/USER_GUIDE.md#android) · [源码构建](apps/android/README.md)

<a id="harmonyos"></a>

### 鸿蒙 HarmonyOS（开发版）

PC 端可控制和被控制，复用桌面界面与桌面墙；手机和平板使用原生 ArkUI 控制端，支持触控、外接键鼠、多屏、文本剪贴板和文件收发。PC 录屏与输入控制需要系统授权，真机和长期会话验收仍在进行。

[使用与限制](docs/USER_GUIDE.md#harmonyos) · [构建与签名](apps/harmony/README.md) · [PC 说明](apps/harmony/desktop-port/README.md) · [移动端功能](apps/harmony/MOBILE_PARITY.md)

<a id="windows-service"></a>

## 无人值守与无头运行

- **Windows：** CrossDesk Service 支持锁屏、登录和安全桌面控制。安装版 Release 开启“开机自启”后，登录前后使用同一 IP 直连密码；用户登录后客户端自动启动到系统托盘，已有远控连接继续保留。便携版和 Debug 不提供此开关。无显示器时会尝试准备虚拟显示器，并优先恢复已记录的显示分辨率。功能限制及启停命令见 [Windows 无人值守指南](docs/USER_GUIDE.md#windows-service)。
- **macOS** 在已登录且未连接显示器的 Mac 上，CrossDesk 可自动创建虚拟屏，无需单独安装 Snug。内置虚拟屏的实现改编自 [Snug 2.8.0](https://github.com/zephyr4123/snug/tree/v2.8.0)。
- **Linux：** 可复用现有桌面，也可创建独立 Xvfb / Xfce 会话，操作方法见 [Linux 无头运行](docs/HEADLESS.md)。

<a id="self-hosting"></a>

## 自托管（已移除）

本分支不包含信令服务器、TURN 中继或自托管配置。仅支持 IP 直连；控制端与被控端需要在局域网或 VPN 内互相可达。

<a id="development"></a>

## 文档与反馈

- [使用指南](docs/USER_GUIDE.md)：安装、连接、会话操作、设置和无人值守。
- [常见问题](docs/FAQ.md)：连接失败、黑屏、系统权限及文件位置。
- [连接与可信设备](docs/CONNECTIONS.md)：选择连接方式、配对及迁移身份。
- [更新客户端](docs/UPDATER.md)：从 GitHub Releases 手动更新、安装与失败后的处理。
- [源码构建](docs/BUILD.md)：依赖、编译、打包和签名。
- [架构与集成](docs/README.md#构建与集成)：GUI 和连接架构、CLI / MCP 接口、各平台适配。
- [版本与发布](docs/VERSIONING.md)：组件版本同步、发布编号及更新清单。

遇到问题时，可在桌面端主菜单打开 **反馈与建议**，导出诊断日志，并 [提交问题](https://github.com/eivgogo/CrossDesk-Direct-IP/issues)。请附上两端系统、客户端版本、连接方式、报错及复现步骤；分享前检查日志和截图中的私人信息。详见 [反馈与诊断日志](docs/USER_GUIDE.md#feedback)。

<a id="sponsor"></a>

## 支持上游

本分支不接受赞助或捐赠。如果 CrossDesk Direct IP 对你有帮助，可以考虑支持原项目：[爱发电](https://afdian.com/a/kunkundi) · [Ko-fi](https://ko-fi.com/kunkundi) · [GitHub Sponsors](https://github.com/sponsors/kunkundi)。

## 致谢与许可

本项目是 JUNKUN DI 的 [CrossDesk](https://github.com/kunkundi/crossdesk) 的非官方分支。感谢 HelloGitHub、阮一峰的科技爱好者周刊与 LinuxDo 社区对原项目的推荐与支持。

Copyright (c) 2026 JUNKUN DI.

CrossDesk Direct IP 使用 [GPL-3.0-only](LICENSE) 许可，与上游一致。隐私说明见 [隐私政策](PRIVACY.md#中文)。

上游发布包通过 SignPath 与 Apple 证书签名；本分支的构建未签名、未公证。

