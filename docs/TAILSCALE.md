# 内嵌 Tailscale（tsnet 用户态网络）

[返回首页](../README_ZH.md) · [连接方式](CONNECTIONS.md) · [连接架构](connection-architecture.md)

CrossDesk 内置了一个基于 [Tailscale tsnet](https://tailscale.com/kb/1244/tsnet) 的用户态节点。它不安装官方 Tailscale 客户端，不创建 TUN/TAP 虚拟网卡，也不需要管理员权限，但能让两台电脑加入同一个 tailnet 并互相直连：

- 被控端：CrossDesk 在 tailnet 地址上监听原有的 IP 直连接口。
- 控制端：在 IP 直连对话框里填写对方的 tailnet 地址（`100.x.x.x:52888`）或 MagicDNS/主机名，CrossDesk 会通过自己的内嵌节点拨号。
- 信令通道（TLS over WebSocket）和 MiniRTC 媒体通道（UDP）都通过内嵌节点转发；NAT 穿透由 Tailscale 的 magicsock 完成。能打洞时走点对点直连，打不通时自动回退到 Tailscale DERP 中继（仍然端到端加密）。

## 使用步骤

两端都需要配置，并加入**同一个 tailnet**：

1. 打开 **设置 → 常规 → Tailscale 内嵌网络**，勾选“启用 Tailscale（tsnet 用户态）”。
2. 填写 **Tailscale 主机名**：例如 `instabox`。同一 tailnet 内不能有两台设备使用同一个主机名；留空时使用本机计算机名。
3. 填写 **Tailscale Auth Key**：在 Tailscale 管理控制台创建 auth key（`tskey-...`）。带标签、可重用或一次性（ephemeral）的 key 都可以；建议使用短有效期 key。已经登录过且状态目录仍保留的节点，可以留空 auth key 继续使用原节点身份。
4. 保存设置。设置页状态会显示 `已加入 tailnet · 100.x.x.x:52888`，地址旁的按钮可以复制该地址。
5. 控制端在 IP 直连输入框中填写 `100.x.x.x`（端口默认 `52888`），或填写对方的主机名 / MagicDNS 全名（需要在 tailnet 的 DNS 设置中启用 MagicDNS），再输入被控端的 6 位 IP 直连密码即可连接。

被控端的 tailnet 地址可以在设置页看到；局域网 IP 直连与 Tailscale 连接可以同时使用，互不影响。被控端的 tailnet 监听端口跟随 IP 直连的端口设置（默认 `52888`）。

## 网络与安全

- 只需要出站 HTTPS（访问 Tailscale 控制面）和 UDP（打洞 / 与对端通信）。如果 UDP 被完全阻断，连接会回退到 DERP 中继，此时延迟和带宽受中继影响。
- 不创建系统网络接口，因此其他程序不能通过 `100.x` 访问这台机器；只有 CrossDesk 自己的直连通道会进入 tailnet。节点不会发布子网路由，也不作为 exit node。
- tailnet 的访问控制（ACL）仍由 Tailscale 管理；CrossDesk 原有的 TLS 证书校验和 6 位密码认证保持不变。
- auth key 不会写入 `config.ini` 或日志：在 macOS / Linux / Windows 上保存到 `config.ini` 同级的 `tailscale/authkey` 私有文件（POSIX 权限 0600，Windows 使用当前用户 ACL）。节点状态和日志在 CrossDesk 配置目录的 `tailscale/` 下（`bridge.log` 仅记录节点状态，不记录 auth key）。
- 节点身份保存在配置目录 `tailscale/` 的 tsnet 状态文件（`tailscaled.state`）中。删除该目录会丢失节点身份，下次需要重新提供 auth key。

## 实现说明

- `apps/desktop/src/network/tailscale/bridge/`：随 CrossDesk 一起分发的 Go 辅助程序 `crossdesk-tailscaled`，使用 `tailscale.com/tsnet` 创建用户态节点，并通过本机回环 HTTP API 提供状态、TCP 转发和 UDP 中继。它由 CrossDesk 启动和停止，不会单独安装或常驻。tsnet 来自 Tailscale 项目（BSD-3-Clause）。
- `apps/desktop/src/network/tailscale/tailscale_bridge.*`：CrossDesk 侧对辅助进程和 API 的封装。
- `apps/desktop/src/network/lan/lan_transport.cpp`：`ConnectTailnet` / `Listen(..., loopback_tunnel=true)` 把 tailnet 连接映射到本机回环转发器，并在通道上保留真实的 `100.x` 本端/对端地址。
- MiniRTC：为 tailnet 会话启用 loopback relay 模式，将 ICE 的 UDP 端口固定为由会话 ID 推导出的虚拟端口，由辅助程序经 tsnet 转发；这样视频、音频和数据流也走 tailnet，而无需系统虚拟网卡。

构建需要 Go 1.25 或更新版本。xmake 在构建 `crossdesk` 时会自动编译 `crossdesk-tailscaled` 并放到可执行文件旁边；macOS、Linux、Windows 打包脚本会一并放入安装包。
