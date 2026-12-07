<div align="center">
  <img src="docs/images/crossdesk-banner.svg" width="420" alt="CrossDesk 标志：图标在左，双色文字在右" />
  <p>轻量、跨平台的局域网远程桌面，通过 IP 直连控制电脑，用桌面墙集中查看与操控多台设备。</p>
  <p><a href="https://www.crossdesk.cn/">官方网站</a> · <a href="https://github.com/kunkundi/crossdesk/releases">下载客户端</a> · <a href="#build">构建指南</a> · <a href="README.md">English</a> · <a href="README_RU.md">Русский</a> · <a href="README_JA.md">日本語</a></p>
</div>

> **本分支为 IP 直连版。** 已移除设备 ID、自托管服务器、TURN 中继、HTTP 代理、CLI/MCP/Web 的 ID 接入和官方自动更新；仅保留桌面与移动端的 IP 直连。下方部分通用文档可能仍描述上游功能，以本说明和设置界面为准。

<div align="center">

[![Platforms](https://img.shields.io/badge/platform-Windows%20%7C%20macOS%20%7C%20Linux%20%7C%20iOS%20%7C%20Android%20%7C%20HarmonyOS-blue?style=flat)](#download)

[![Clients](https://img.shields.io/badge/client-Desktop%20%7C%20Mobile%20%7C%20Web%20%7C%20CLI-2ea44f?style=flat)](#download)

[![Release](https://img.shields.io/github/v/release/kunkundi/crossdesk?style=flat)](https://github.com/kunkundi/crossdesk/releases)
[![npm](https://img.shields.io/npm/v/%40chunkdash%2Fcrossdesk-cli?style=flat)](https://www.npmjs.com/package/@chunkdash/crossdesk-cli)
[![Build](https://img.shields.io/github/actions/workflow/status/kunkundi/crossdesk/build.yml?style=flat&label=build)](https://github.com/kunkundi/crossdesk/actions/workflows/build.yml)
[![License: GPL v3](https://img.shields.io/badge/license-GPL--3.0-blue?style=flat)](LICENSE)
[![Stars](https://img.shields.io/github/stars/kunkundi/crossdesk?style=flat&label=stars)](https://github.com/kunkundi/crossdesk/stargazers)

</div>

<p align="center">
  <a href="https://trendshift.io/repositories/17514?utm_source=repository-badge&amp;utm_medium=badge&amp;utm_campaign=badge-repository-17514" target="_blank" rel="noopener noreferrer"><img src="https://trendshift.io/api/badge/repositories/17514" alt="kunkundi%2Fcrossdesk | Trendshift" width="250" height="55"/></a>
</p>

<p align="center">
  <a href="https://trendshift.io/repositories/17514?utm_source=trendshift-badge&amp;utm_medium=badge&amp;utm_campaign=badge-trendshift-17514" target="_blank" rel="noopener noreferrer"><img src="https://trendshift.io/api/badge/trendshift/repositories/17514/daily?language=C%2B%2B" alt="kunkundi%2Fcrossdesk | Trendshift" width="250" height="55"/></a>
  <a href="https://trendshift.io/repositories/17514?utm_source=trendshift-badge&amp;utm_medium=badge&amp;utm_campaign=badge-trendshift-17514" target="_blank" rel="noopener noreferrer"><img src="https://trendshift.io/api/badge/trendshift/repositories/17514/weekly?language=C%2B%2B" alt="kunkundi%2Fcrossdesk | Trendshift" width="250" height="55"/></a>
  <a href="https://trendshift.io/repositories/17514?utm_source=trendshift-badge&amp;utm_medium=badge&amp;utm_campaign=badge-trendshift-17514" target="_blank" rel="noopener noreferrer"><img src="https://trendshift.io/api/badge/trendshift/repositories/17514/monthly?language=C%2B%2B" alt="kunkundi%2Fcrossdesk | Trendshift" width="250" height="55"/></a>
</p>

## 特别赞助

<table border="1">
<tbody>
  <tr>
    <td align="center" valign="middle" width="160">
      <a href="https://crossdesk.hualong-ai.com/">
        <img src="apps/desktop/src/gui/ui/icons/sponsors/hualongai.png" width="128" height="128" alt="HuaLongAI 华龙算力" />
      </a>
    </td>
    <td valign="middle">
      <p><strong><a href="https://crossdesk.hualong-ai.com/">HuaLongAI 华龙算力</a></strong></p>
      <p>稳定、高效的 API 中转服务商，主营 Codex、0 注入 Kiro 与 Claude 系列模型。100% 官方源直供、不掺假、高可用，平均 SLA 高于 99.2%。计费透明，Token 级账单可逐笔核验，支持企业合同与发票。</p>
    </td>
  </tr>
</tbody>
<tbody>
  <tr>
    <td align="center" valign="middle" width="160">
      <a href="https://zhenapi.ai/p/crossdesk">
        <img src="apps/desktop/src/gui/ui/icons/sponsors/zhenapi.png" width="128" height="128" alt="ZhenAPI.AI 真API" />
      </a>
    </td>
    <td valign="middle">
      <p><strong><a href="https://zhenapi.ai/p/crossdesk">ZhenAPI.AI 真API</a></strong></p>
      <p>企业级官方大模型 API 中转平台，透明，可靠，支持 Claude、Codex、GPT、Gemini 与 DeepSeek 等全系模型。100% 官方满血直供，不掺水；按量透明计费、余额永不过期，注册送体验金，支持企业合同与发票。</p>
    </td>
  </tr>
</tbody>
</table>

## 项目简介

CrossDesk 是一个局域网 IP 直连远程桌面，支持电脑互控和移动端控制，也能通过桌面墙集中查看与操控多台设备。项目基于 [MiniRTC](https://github.com/kunkundi/minirtc)。设备 ID、自托管、TURN 中继、HTTP 代理、CLI/MCP/Web 的 ID 接入和官方自动更新均已移除。

[主要功能](#features) · [下载与平台支持](#download) · [构建指南](#build) · [快速连接](#quick-start) · [IP 直连](#lan-direct) · [可信设备](#trusted-devices) · [界面预览](#preview) · [使用指南](docs/USER_GUIDE.md) · [文档导航](docs/README.md) · [文档与反馈](#development) · [赞助](#sponsor)

<a id="features"></a>

## 主要功能

- **跨平台远控：** Windows、macOS、Linux 桌面互控，原生 iOS / Android / 鸿蒙移动端可作为控制端；鸿蒙 PC 与移动端处于开发阶段。
- **局域网 IP 直连：** 桌面客户端和 Android、iOS、鸿蒙移动端可通过 IP、端口和六位密码连接电脑，无需云端信令服务；支持独立端口、记住密码和近期设备。
- **终端主控：** 已移除。本分支不再支持通过设备 ID 连接。
- **桌面墙：** 多设备实时预览、分组、放大操控、群控和批量文件分发。
- **画面与声音：** 桌面端默认在两端支持时优先使用 H.265，否则使用 H.264。也可手动选择 H.264 或 AV1。Windows 和启用 CUDA 的 Linux x86-64 可在兼容硬件上使用 AV1 硬编和硬解，支持的 Mac 可硬解 AV1。具备 HEVC 硬解能力的原生移动端可接收 H.265。会话中可开关远端声音、切换画质和远端显示器分辨率，支持高帧率的被控端最高可选 144 FPS。
- **日常协作：** 多显示器切换、键鼠与组合键、文本剪贴板；双栏文件浏览支持目录导航、文件与文件夹双向传输、拖放和任务管理。
- **Agent / MCP：** 已移除。本分支不再提供 ID 接入的 MCP 远程连接。
- **可信设备：** 桌面端可选开启可信设备限制，在连接密码之外校验设备身份；支持复制、粘贴配对信息，提前添加允许访问本机的设备。
- **部署与运维：** 仅 IP 直连；不包含设备 ID、自托管服务器、TURN 中继、HTTP 代理或官方自动更新；支持 SRTP 媒体加密和 Windows 登录前远控。

<a id="download"></a>

## 下载与平台支持

从 [官方网站](https://www.crossdesk.cn/) 或 [GitHub Releases](https://github.com/kunkundi/crossdesk/releases) 下载与你的系统和 CPU 架构匹配的安装包。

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
git clone --recurse-submodules https://github.com/kunkundi/crossdesk.git
cd crossdesk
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

遇到问题时，可在桌面端主菜单打开 **反馈与建议**，导出诊断日志，并 [提交问题](https://github.com/kunkundi/crossdesk/issues)。请附上两端系统、客户端版本、连接方式、报错及复现步骤；分享前检查日志和截图中的私人信息。详见 [反馈与诊断日志](docs/USER_GUIDE.md#feedback)。

<a id="sponsor"></a>

## 赞助与支持

### 支持者

<p>
  <a href="https://afdian.com/u/41c14324f4b511ee8d785254001e7c00"><img src="docs/images/backers/tantiancheng.png" width="48" height="48" alt="TanTianCheng" /></a>
  <a href="https://afdian.com/u/0229e818d9a711f1b32852540025c377"><img src="docs/images/backers/afdian-avatar-purple.png" width="48" height="48" alt="爱发电用户_KwnM" /></a>
  <a href="https://afdian.com/u/1dfe098add7011f180f252540025c377"><img src="docs/images/backers/afdian-avatar-purple.png" width="48" height="48" alt="爱发电用户_k7rE" /></a>
  <a href="https://afdian.com/u/52890a84df4011f1be6a525400c8052f"><img src="docs/images/backers/afdian-avatar-purple.png" width="48" height="48" alt="爱发电用户_52890" /></a>
  <a href="https://afdian.com/u/49d40918e87311efb07a5254001e7c00"><img src="docs/images/backers/xs-guend.png" width="48" height="48" alt="XS.GUEND" /></a>
  <a href="https://afdian.com/u/e9addbece5b211f1970052540025c377"><img src="docs/images/backers/afdian-avatar-purple.png" width="48" height="48" alt="爱发电用户_e9add" /></a>
  <a href="https://afdian.com/u/ec7329c4bc1511eda50252540025c377"><img src="docs/images/backers/afdian-avatar-yellow.png" width="48" height="48" alt="爱发电用户_ucXS" /></a>
  <a href="https://afdian.com/u/16035876e7dd11f19a125254001e7c00"><img src="docs/images/backers/afdian-avatar-blue.png" width="48" height="48" alt="爱发电用户_Bvxr" /></a>
  <a href="https://afdian.com/u/16e41a40e81011f1916a52540025c377"><img src="docs/images/backers/afdian-avatar-purple.png" width="48" height="48" alt="爱发电用户_YBPw" /></a>
  <a href="https://afdian.com/u/71c92d5ea13f11ed9aa55254001e7c00"><img src="docs/images/backers/wang-songya.png" width="48" height="48" alt="汪凇涯" /></a>
  <a href="https://afdian.com/u/6015f4c0e88011f184be525400c8052f"><img src="docs/images/backers/afdian-avatar-blue.png" width="48" height="48" alt="Google" /></a>
  <a href="https://afdian.com/u/6d43b79ce9b411f198c952540025c377"><img src="docs/images/backers/afdian-avatar-purple.png" width="48" height="48" alt="爱发电用户_6d43b" /></a>
  <a href="https://afdian.com/u/415f656eea1711f187dd52540025c377"><img src="docs/images/backers/afdian-avatar-purple.png" width="48" height="48" alt="爱发电用户_3kYf" /></a>
  <a href="https://afdian.com/u/24dcb50cebc211f1a8a852540025c377"><img src="docs/images/backers/afdian-avatar-purple.png" width="48" height="48" alt="爱发电用户_24dcb" /></a>
  <a href="https://afdian.com/u/7ce8a018ebcb11f1ad9352540025c377"><img src="docs/images/backers/afdian-avatar-purple.png" width="48" height="48" alt="爱发电用户_7ce8a" /></a>
  <a href="https://afdian.com/u/c01fb29cc9c011efa6c052540025c377"><img src="docs/images/backers/trixie.png" width="48" height="48" alt="Trixie" /></a>
  <a href="https://afdian.com/u/42db1258ebed11f18cfa5254001e7c00"><img src="docs/images/backers/afdian-avatar-purple.png" width="48" height="48" alt="爱发电用户_42db1" /></a>
</p>

### 参与赞助

如果 CrossDesk 对你有帮助，欢迎通过以下平台赞助，支持项目的持续开发、跨平台测试与日常维护。感谢你的支持！

[![爱发电](https://img.shields.io/badge/%E7%88%B1%E5%8F%91%E7%94%B5-946CE6?logo=afdian&logoColor=white)](https://afdian.com/a/kunkundi)
[![Ko-fi](https://img.shields.io/badge/Ko--fi-FF6433?logo=kofi&logoColor=white)](https://ko-fi.com/kunkundi)
[![GitHub Sponsors](https://img.shields.io/badge/GitHub_Sponsors-C93C45?logo=githubsponsors&logoColor=white)](https://github.com/sponsors/kunkundi)

## 致谢与许可

感谢 [HelloGitHub](https://hellogithub.com/)、[阮一峰的科技爱好者周刊](https://github.com/ruanyf/weekly) 与 [LinuxDo](https://linux.do) 社区的推荐、交流与支持。

Copyright (c) 2026 JUNKUN DI.

CrossDesk 使用 [GPL-3.0-only](LICENSE) 许可。隐私说明见 [隐私政策](PRIVACY.md#中文)。

### Code signing policy

CrossDesk 使用 SignPath.io 为本仓库构建的官方 Windows 发布包提供代码签名。

**Free code signing provided by [SignPath.io](https://signpath.io/), certificate by [SignPath Foundation](https://signpath.org/).**

- **Committers and reviewers（代码提交与审核）：** [kunkundi](https://github.com/kunkundi)
- **Approvers（签名审批）：** [kunkundi](https://github.com/kunkundi)
