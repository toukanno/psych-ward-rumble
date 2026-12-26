# WARD 03 / Unreal Engine 5.9 移行チェック

## 位置づけ

Ward.uproject は UE 5.9 を指定します。移行前の main は 308b36a です。UE 5.9 のコンパイル、MetaHuman 描画、実配布の確認は保留です。[一括検証手順](GRAPHICS_RESUME.md) を参照してください。

- #24: 版選択と誤起動防止
- #22: C++ Editor / Shipping ビルド
- #23: MetaHuman、DNA、Groom 互換性
- #25: `-WardTest` 回帰確認
- #26: 5.9 配布の隔離検証
- #27, #28, #29: 入力、再戦、旧設定

## Windows 環境と移行手順

1. 既存 5.8 の作業コピー、Git 対象外の生成アセット、設定、検証済み ZIP をバックアップ。5.9 は別の Git worktree / 作業フォルダーで使用する。5.9 で保存したアセットを旧版へ戻さない。
2. Epic Games Launcher で UE 5.9 と対応する MetaHuman Creator Core Data を準備。Visual Studio の C++ ゲーム開発コンポーネントと Windows SDK は [Epicの対応表](https://dev.epicgames.com/documentation/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine) を参照して選択する。
3. 5.9 側の `Ward.uproject` は EngineAssociation を 5.9 とする。初回は旧版の Binaries、Intermediate、Saved、DerivedDataCache、Dist をそのまま使わず、ローカル素材は必要なものだけバックアップからコピー。既存資産の変換も候補側だけで行う。
4. コマンドプロンプトで対象版を確定（例。実際のパスに合わせる）。

```bat
set "WARD_ENGINE=C:\Program Files\Epic Games\UE_5.9\Engine"
py -3.10 Tools\EnginePath.py --project-version
py -3.10 Tools\EnginePath.py
Build.cmd
Play.cmd
```

エンジンの自動選択は指定版のみ候補にし、明示されたパスが別版ならエラーにする。両版の共通ツールはプロジェクト指定版が 5.8 なら 5.8 を選択する。ターゲットの include order は現時点で Unreal5_8 を維持し、UBT 実測に従って必要な変更だけを行う。互換性確認までは実験的な新機能を有効にしない。

## 回帰と出荷ゲート

|順番|操作・合格条件|現在の検証|
|---|---|---|
|1|エンジン検出、設定移行、オフライン配布検証|模擬環境テスト|
|2|WardEditor Development のコンパイル。SDK / compiler / UE version を記録|Windows未実行|
|3|MetaHumanCharacter、RigLogic、HairStrands、ProceduralMeshComponent の読み込み。6人の DNA、LOD2、Groom、首、表情、SKM_Face の変化を比較|Windows未実行|
|4|`py -3.10 Tools\Release.py --local`（クラウド再リグなし）で Shipping を生成し WardTest を通過|Windows未実行|
|5|既存個別リグを使う場合だけ `--verify-cloud` でローカル検証。新規クラウド処理は別途明示実行|Windows未実行|
|6|キーボード・物理コントローラー、旧設定と不正設定、練習/通常、同じシード再戦、3段階難易度、90試合集計|Windows未実行|
|7|配布ZIPを新規フォルダーに展開し起動。SHA-256、CRC、engineVersion、試合判定と画像を確認|Windows未実行|

通常の `Package.cmd` の既定出力は 5.9 では `Dist/UE_5.9/Windows` です。リリース検査後の ZIP/JSON は `Dist/Ward03-UE5.9-Local.*` または `Dist/Ward03-UE5.9-MetaHuman.*` になり、既存の `Ward03-Local.zip` と `Ward03-MetaHuman.zip` を上書きしません。JSONにはエンジンのパッチ版まで記録します。移行コピーを指定して作業し、Steamへの配布は検証後に別途行います。

## エンジン不要の検証

```sh
python -B Tools/TestEnginePath.py
python -B Tools/TestRelease.py
python -B Tools/TestFaceTrack.py
c++ -std=c++17 -Wall -Wextra -Werror -pedantic Tools/TestMatchRules.cpp -o ward-rules-test
./ward-rules-test
c++ -std=c++17 -Wall -Wextra -Werror -pedantic Tools/TestSettingsRules.cpp -o ward-settings-test
./ward-settings-test
```

公式資料：
- [Unreal Engine 5.9 release notes](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes)
- [MetaHuman 5.9 upgrade scenarios](https://dev.epicgames.com/documentation/metahuman/metahuman-5-9-upgrade-scenarios-in-unreal-engine)

公式文書に沿ってプロジェクトとキャラクター資産の移行は分けて扱う。既存 GPU 実測結果を5.9の結果として流用しない。
