<div align="center">
  <img src="docs/images/crossdesk-banner.svg" width="420" alt="CrossDesk" />
  <h1>CrossDesk Direct IP</h1>
  <p>IP 直接接続だけに絞った CrossDesk のフォークです。クラウド、リレー、セルフホストサーバー、公式の自動更新はありません。</p>
  <p><a href="https://github.com/eivgogo/CrossDesk-Direct-IP/releases">ダウンロード</a> · <a href="README.md">English</a> · <a href="README_ZH.md">中文</a> · <a href="README_RU.md">Русский</a></p>
</div>

> **非公式フォーク・IP 直接接続のみ。** リポジトリ名を **CrossDesk Direct IP** に変更し、オリジナルとの違いを明確にしました。デバイス ID、セルフホストサーバー、TURN リレー、HTTP プロキシ、CLI/MCP/Web の ID 接続、公式自動更新は削除されています。デスクトップとモバイルの IP 直接接続のみを提供します。

## オリジナルとの違い

| 項目 | オリジナルの CrossDesk | CrossDesk Direct IP |
| --- | --- | --- |
| 接続方法 | シグナリングサーバー経由のデバイス ID、または IP 直接接続 | **IP 直接接続のみ**（LAN、VPN、パブリック IP） |
| セルフホストサーバー | 対応 | **削除** |
| TURN リレーと HTTP プロキシ | 対応 | **削除** |
| Web クライアント、CLI、MCP | デバイス ID で接続 | **削除** |
| 更新 | 公式の更新確認と自動更新 | **Releases から手動でダウンロード** |
| CI | push とタグで実行 | **手動実行のみ（`workflow_dispatch`）** |
| リリース署名 | SignPath と Apple の証明書 | **未署名ビルド** |

## ドキュメント

- [英語 README](README.md) / [中国語 README](README_ZH.md): 機能、ビルド、使い方の詳細。
- [ビルド](docs/BUILD_EN.md) · [ユーザーガイド](docs/USER_GUIDE_EN.md) · [FAQ](docs/FAQ.md#english)
- このリポジトリのビルドは署名も公証もされていません。macOS と Windows では初回起動時に警告が表示されます。

## 謝辞とライセンス

[CrossDesk](https://github.com/kunkundi/crossdesk)（JUNKUN DI）の非公式フォークです。ライセンスは [GPL-3.0-only](LICENSE) で、オリジナルと同じです。プライバシーポリシー: [PRIVACY.md](PRIVACY.md#english)。
