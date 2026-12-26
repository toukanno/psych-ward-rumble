# WARD 03 — UE 5.9 Steam 出荷候補

この手順の実行前はビルド済み・Steam対応済みと判定しない。既存の5.8、Local、MetaHuman ZIPは上書きしない。

## Windowsで実行する

1. Windows、UE 5.9、Visual Studioの対応C++ツールセット/Windows SDK、Git、Python 3.10、Pillowを準備する。UE 5.9の別作業コピーで、正しく使用許諾された6人分の個別DNA/Groomを復元する。元の作業コピーを保存する。
2. 正確なブランチのコミットをチェックアウトし、追跡対象の変更をコミットしてから実行する。

```bat
py -3.10 -m pip install "Pillow>=10,<12"
set "WARD_ENGINE=C:\Program Files\Epic Games\UE_5.9\Engine"
SteamRelease59.cmd
```

クラウドへの新規リグ依頼やカメラ起動は行わない。個別リグ不足、版不一致、ビルド失敗、試験失敗で停止する。必要な素材を取得する作業と利用許諾の確認は別途行う。

自動ゲート:
- 5.9の実際のEngine Build.version、ソースのコミット、Editor Development ビルド、顔・首・補正の検査。
- Windows Shipping のパッケージ化、PEとクック済みデータを確認。
- 同パッケージのWardTestを起動。6リグ、スクリーンショット、回帰判定、10スナップショットの同一シード比較を記録。
- 同パッケージのWardSeries（90試合：従来方式）とWardMatrix（90試合：3難易度×2ステージ×3ルール×5シード）。欠落、重複、未決着、非有限状態、時間と得点の異常をFAILとして扱う。
- 1080p/Groomオン・オフの6ベンチマーク。バランスや最低動作環境は実測結果をレビューして人が判断する。
- 使用ファイルのSHA-256付き素材一覧、ZIP整合性、証拠ファイルとコミットを紐付けたJSON。成功時だけ `Dist/SteamCandidates/<固有フォルダー>` に候補が生成される。

## SteamPipe (アップロードしないローカル準備)

既存Steamworksの実際のAppID/DepotIDを使用する。自動候補がある場合、以下のコマンドで検証し、ローカルのコンテンツとVDFを生成する。AppIDとDepotIDの数字は例ではない実際の値に置き換える。

```bat
py -3.10 Tools\SteamGate.py verify "<候補ディレクトリ>\Ward03-UE5.9-MetaHuman.json"
py -3.10 Tools\SteamGate.py stage "<候補ディレクトリ>\Ward03-UE5.9-MetaHuman.json" "<新しいSteam作業ディレクトリ>" --app-id <APP_ID> --depot-id <DEPOT_ID>
```

- SteamのcontentディレクトリにはShipping実行ファイルと必要データのみを配置する。任意の開発者向け顔入力Python/CMD、デバッグ記号、ログやテストAppIDを除外。通常のゲームにはカメラやPythonは不要。
- `preview.vdf` はPreview=1。 `--private-upload-config` を追加指定したときに限り、Preview=0の私的アップロード用設定も生成する。SetLiveは付けず、SteamCMDへのログイン・アップロード・公開は一切自動実行しない。
- SteamworksでWindowsのみ、起動ファイル `Ward.exe`、適切なVisual C++/DirectX再配布ランタイム、デポ、パッケージを設定し、非公開テストでインストールと更新を確認する。
- `ManualChecks.json` は全てpendingで生成する。候補の同一ハッシュに対して、実機、操作、画面、素材権利、Steamの非公開配布を検証した人が証拠と結果を記載する。

```bat
py -3.10 Tools\SteamGate.py manual "<候補ディレクトリ>\Ward03-UE5.9-MetaHuman.json" "<候補ディレクトリ>\ManualChecks.json"
```

上記が成功しても、Valveの承認や公開済みを意味しない。ストアページとゲームビルドはそれぞれ審査が必要。Windows試験証拠や個別素材権利、Steamworksの実際の設定がない状態では公開を保留する。

## 公開前のストア表示の方針

初期版は架空の成人による1人用3対3枕アクション、Windows、日本語UI。短期/標準/長期、病棟と談話室を実際に動作確認後に記載する。フルリプレイ・新規7人目・完全なコントローラー対応・具体的な最低GPUは検証前に宣伝しない。顔追跡ツールを含まないSteamデポの説明と、任意イベントの内容申告を一致させる。スクリーンショットは候補の実画面を使用する。

公式資料:
- [UE 5.9 Packaging](https://dev.epicgames.com/documentation/unreal-engine/packaging-your-project?application_version=5.9)
- [SteamPipe Uploading](https://partner.steamgames.com/doc/sdk/uploading?language=japanese)
- [Steam Review Process](https://partner.steamgames.com/doc/store/review_process)
- [Steam Release Process](https://partner.steamgames.com/doc/store/releasing)
