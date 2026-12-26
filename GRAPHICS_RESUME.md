# グラフィック作業の再開・実画面検証

基本方針：既存の Windows / UE 5.8 / DX11 ゲームを維持する。main には統合していない。

## オフラインで確認できたもの
- `py -3.10 -B Tools/TestGraphics.py`：プロファイル、首のデータ、オプションの互換性、ベンチマーク計算。
- `py -3.10 -B Tools/TestVisualQA.py`：合成画像を用いた欠損・重複・白黒画面・解像度・比較レポートの検査。ゲーム画面ではない。
- `py -3.10 -B Tools/TestRelease.py`：既存のリリース検査（模擬データ）。
- `py -3.10 -B Tools/TestFaceTrack.py`：既存の顔入力経路（模擬デバイス）。

## 実機側の順序
1. `Build.cmd` で UE Editor をコンパイルし、欠けている生成物を作成する。
2. `py -3.10 Tools/Release.py --local` で Shipping パッケージ、343枚の専用画像（人物180・環境21・姿勢90・施設16・手36）、通常のゲーム回帰を実行する。Epic のクラウド登録不要。
3. `Saved/Release/Ward03-Local-*/VisualQA/manifest.json` と同じディレクトリの `Saved/Screenshots/Windows` を確認する。
4. 人物画像は portrait 00-05、制服 0-2、view 00-09（正面・左・背面・右・上・下・待機・歩行・走行・被弾）を網羅する。
   環境21枚（照明・雰囲気7条件×3視点）と姿勢90枚（6人物×5プレビュー動作×3位相）は EnvironmentQA / PoseQA に保存されます。姿勢はプレビュー専用で、ゲーム内のインタラクション追加を表すものではありません。
5. ピクセルの異常、首の継ぎ目、影、貫通、膝やゲームプレイを目視確認し、課題台帳の SOURCE/BASE/WAIT を更新する。
6. 同一バージョンの撮影・計測スキーマで得た比較元の Saved を保持し、次回の実行は新しいディレクトリに出力する。比較例：
   `py -3.10 Tools/VisualQA.py Dist/Windows/Ward.exe Saved/QA-next --baseline Saved/QA-before/Saved`
7. `py -3.10 Tools/Benchmark.py --resolution 1280x720 --resolution 1920x1080 --quality low --quality medium --quality high` にて実機性能を比較する。

自動検査はファイルの欠損・サイズ・重複・画像内容の粗い異常、回帰テストの失敗を検出する。画質、人体の自然さ、60FPS達成は実際の画像と計測で判定する。自動検査だけで DONE にしない。
未適用の項目、とくに追加モーション、屋外や別施設、特殊マテリアル、Groom・LOD・病棟ホラー演出は実機上で既存ゲーム体験を確認して順次対応する。

## オフライン反復

- `py -3.10 -B Tools/OfflineGraphicsLoop.py`：4テストスイート、Python構文、200項目の台帳、ソースのハッシュを検査。
- `--watch` は編集後の再テスト用で、自動でメッシュや素材を生成し直すことはありません。終了には Ctrl+C を使用します。
- C++コンパイラが存在する環境では、UE非依存の姿勢補間・体型補間のネイティブテストも実行します。
- 人物QAは `VisualSeam.csv` の全180ケース×50接合点で距離差0.05cm以下・法線内積0.995以上を要求します。撮影結果とUEビルドの成否は別途確認してください。

## 施設・リソースの追加検証

- `py -3.10 Tools/VisualQA.py Dist/Windows/Ward.exe Saved/FacilityQA --facility` は本編マップから分離した8場面×2視点を描画します。実際のプレイ・衝突・移動や材質の完成を意味しません。
- `py -3.10 Tools/MeasureResources.py Dist/Windows/Ward.exe Saved/ResourceQA --resolution 1920x1080 --quality 2` は別の実行でプロセスツリーのCPU累積秒、ワーキングセット、プライベートメモリ、WDDM GPU専用/共有メモリを採取します。GPUカウンターの合計は推定値で、GPU全体の物理VRAM使用量ではありません。取得不能はnull。測定処理自体が負荷を生むためFPSはBenchmark.pyの独立実行を使います。
- 残り5項目は実メッシュ・素材・UE検証を要するため、安易に代理画像や未検証の実装をDONEにしません。

低品質設定には24cm以下の静的背景装飾のみ影無効・23.5m距離カリングを追加しました。通常/高品質では従来どおりです。実機で表示の消失が目立たないか確認してください。

## 手・LOD・皮膚の追加検証

- `py -3.10 Tools/VisualQA.py Dist/Windows/Ward.exe Saved/HandQA --hand`：6体型×3姿勢×2視点。手単体の形状試作、本編未統合。
- `py -3.10 Tools/MeshAudit.py`：生成済みHead.binの実三角形と首50点の隣接範囲を調査する。実行結果はSaved/Release/MeshAudit.json。ポリゴンを削除しない。
- 任意のSSS比較：Build.cmdで通常素材を生成後、UE Editor-Cmdの `-run=pythonscript -script=Tools/SkinPreview.py -nullrhi -unattended` をプロジェクト指定付きで実行し、再パッケージする。その後 `py -3.10 Tools/VisualQA.py Dist/Windows/Ward.exe Saved/SkinQA --skin-preview --baseline Saved/QA-before/Saved`。ベース素材と比較する180枚は、既定343枚とは別。素材欠損は失敗扱い。
- 低品質時のみ遠距離のNPC顔更新を10Hzまで減らす。中・高品質は近接30Hz/遠距離15Hz、QAとプレイヤーは近接の更新間隔を維持。モデルのポリゴンLODではない。
