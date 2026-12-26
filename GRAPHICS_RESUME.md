# WARD 03 グラフィック検証の再開方法

対象は Windows、UE 5.8、DX11。変更は `fix/neck-seam-offline` に保持する。進捗と未検証箇所は [200項目の台帳](GRAPHICS_TASKS.md) を参照。実機ビルド、ゲーム画面、プレイ、FPSはいずれも未確認。

## PCに接続せずに再現できる検査

Python 3.10、Pillow、C++17が使える `c++` と、リポジトリの Art/Scan0,1,2,5,6,8,9.png を使う。全検査は次の1行で実行する。

```sh
python -B Tools/OfflineGraphicsLoop.py
```

- `Saved/GraphicsOffline/last.json` に集計、実行別のフォルダに各ログを出力。7スイートで人体の計算、スクリーンショット判定、配布手順、表情入力、反復処理、材質生成、実画像のUVを検査する。UE依存部分には模擬データを使用。スキップ、タイムアウト、検査中の変更は合格に含めない。
- `--watch` を付けると変更のたびに再検査し、台帳の全200件がDONEかつ全検査合格で終了する。Ctrl+Cでも終了できる。監視は起動したプロセスの存続中のみ。ソースの自動書き換えや実画面の目視判定は行わない。
- `python -B Tools/CheckNeck.py --analytic` は6人×3制服×7動作×61フレーム×50点の計384,300サンプルを照合する。今回の理論上の最大位置差は約2.89×10⁻¹⁴ cm。結果は `Saved/GraphicsOffline/NeckAnalytic.csv`。実メッシュは別検査。
- `python -B Tools/ScanAudit.py --original` は白衣の裾5断面を取り除いた現行形状に対してUV端25か所の補正だけを無効化する。補正前は補間行8件、隣接行を含む検査で33件の背景色候補があり、終了コード1を返す。`python -B Tools/ScanAudit.py` で両方0件。
- `python -B Tools/PortraitAudit.py` は6人の顔の前後と襟への補間を検査。3,234,775サンプル中、背景色候補0件。スキャン範囲は重複を含む。GPUで縮小した結果や影は未確認。

## Windowsでのビルド・撮影・比較

UE 5.8 と Windows のビルド環境があるマシンで、プロジェクト直下から実行する。既存のローカル生成パイプラインを使い、クラウドでのリグ生成を要求しない。

```powershell
# 初回のビルドから開始し、ソース変更ごとに同じ手順を繰り返す
py -3.10 -B Tools/GraphicsBuildLoop.py --watch
```

1. `Tools/Release.py --local --graphics-preview` が Build.cmd と表情生成、Head.bin の実際の首輪郭、Shippingパッケージ、撮影、通常ゲーム回帰20枚とケース検証、ZIP検証を実行。配布物は Dist、撮影と実行ファイルは `Saved/Release/Ward03-Local-*` に分けて残す。試作を省く単発ビルドは `py -3.10 Tools/Release.py --local`。
2. 既定の撮影は人物180枚、環境21枚、姿勢90枚、施設16枚、手36枚の計343枚。各群の manifest.json と Saved/Screenshots/Windows を確認する。人物は6人×3制服×10視点で、正面・左・背面・右・上・下・待機・歩行・走行・被弾。実装した姿勢、施設、手のうち独立プレビューは本編の動作やマップに未統合。
3. 首は物理輪郭50点の左右端を表裏で別に扱い、各画面で52サンプル照合。位置差0.05cm以内、法線内積0.995以上、UV差0.01画素以内、頂点色一致が必要。旧版の VisualSeam.csv はUV列がないため新しい形式で撮り直す。数値を満たしても、色の段差・照明・衣服との干渉・顎下の影を実画像で確認する。
4. 追加試作は同一ビルドで無効・有効を各108枚撮影。DetailBefore と DetailAfter に原寸画像、DetailComparison.json に差分を出力。眉、被弾時の口、走行時の髪・衣服、足首の正面・背面を比較。全画像で差がなければ比較不成立とする。口内・前歯・舌と眉、減衰する袖・ズボン・補助毛束、靴下の縁はQA限定。全身の布・髪の衝突や靴下全体は未実装。
5. 2回目以降は、直前に成功したビルドと今回の343枚を同じ構図で照合。`Saved/GraphicsBuilds/run-*/` の report.json、build.log、comparison.json に記録。初回から比較する場合は `--baseline "Saved/Release/Ward03-Local-前回の識別子"` を追加する。失敗・ビルド中に変更が起きた場合は比較元を更新しない。失敗後も新しい変更を待つ。出力は自動削除しないため空き容量に注意。
6. 画像を確認して必要な修正を行い、再撮影後に該当IDの判定・根拠を記録する。ファイルの存在、差分値、テスト合格だけでは DONE にしない。監視の終了は Ctrl+C。

## 個別の撮影・計測

以下の `$exe` は上で生成した対象ビルド内の `Windows/Ward.exe` を指す。出力は毎回新しいフォルダを指定する。

```powershell
# 追加表現を個別に切り分ける場合は必要なフラグだけを残す
py -3.10 Tools/VisualQA.py $exe Saved/DetailBefore --detail-shots
py -3.10 Tools/VisualQA.py $exe Saved/DetailAfter --detail-shots --face-details --secondary-motion --socks --baseline Saved/DetailBefore/Saved
py -3.10 Tools/VisualQA.py $exe Saved/FacilityQA --facility
py -3.10 Tools/VisualQA.py $exe Saved/HandQA --hand
py -3.10 Tools/MeasureResources.py $exe Saved/ResourceQA --resolution 1920x1080 --quality 2
py -3.10 Tools/Benchmark.py $exe --resolution 1280x720 --resolution 1920x1080 --quality low --quality medium --quality high
```

- `Tools/MeshAudit.py` は生成済みHead.binの肌と眼球の描画三角形、首50点と隣接範囲を集計。結果は Saved/Release/MeshAudit.json。ポリゴンは削除しない。
- SSSは別試験。通常素材を生成後、UE Editor-Cmdでプロジェクトを指定して `-run=pythonscript -script=Tools/SkinPreview.py -nullrhi -unattended` を実行し、再パッケージする。`Tools/VisualQA.py` の `--skin-preview` と通常人物180枚の `--baseline` を使用。通常素材は上書きしない。
- 低品質では遠距離NPCの顔更新を10Hzまで抑え、24cm以下の静的装飾だけ影無効・23.5m距離カリング。中・高品質は近接30Hz、遠距離15Hz。表情の飛び、背景の突然の消失を確認する。
- WDDMのプロセス別GPUメモリは推定値で、取得不能はnull。CPU累積秒、ワーキングセット、プライベートメモリは別実行で採取し、FPSはBenchmark.pyで独立に計測する。
