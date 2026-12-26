# WARD 03 グラフィック検証の再開方法

対象は Windows、UE 5.8、DX11。変更は `fix/neck-seam-offline` に保持する。進捗と未検証箇所は [200項目の台帳](GRAPHICS_TASKS.md) を参照。実機ビルド、ゲーム画面、プレイ、FPSはいずれも未確認。

## PCに接続せずに再現できる検査

Python 3.10、Pillow、C++17が使える `c++` と、リポジトリの Art/Scan0,1,2,3,4,5,6,8,9.png を使う。全検査は次の1行で実行する。

```sh
python -B Tools/OfflineGraphicsLoop.py
```

- `Saved/GraphicsOffline/last.json` に集計、実行別のフォルダに各ログを出力。18スイートで頭身・肩幅・袖・名札・遠景の三角形とベンチマークの比較処理、撮影結果の判定、配布手順、表情入力、反復処理、材質、UV、服、設備、描画設定、首の骨格、顔形状と表情補正の監査を検査する。UE依存部分には模擬データを使用。スキップ、タイムアウト、検査中の変更は合格に含めない。
- `--watch` を付けると変更のたびに再検査し、台帳の全200件がDONEかつ全検査合格で終了する。Ctrl+Cでも終了できる。監視は起動したプロセスの存続中のみ。ソースの自動書き換えや実画面の目視判定は行わない。
- `python -B Tools/TestAnatomy.py` は WardMode.cpp のメッシュ生成と切替処理を抜き出してC++17で実行する。6人×3制服で252面群・1,179,192三角形を検査。首の1,872点は胴の生成結果と頭の計算上の位置を比較する。描画APIは代替実装で、UEや実頭部の検証は含まない。
- `python -B Tools/CheckNeck.py --analytic` は6人×3制服×7動作×61フレーム×50点の計384,300サンプルを照合する。今回の理論上の最大位置差は約2.91×10⁻¹⁴ cm。結果は `Saved/GraphicsOffline/NeckAnalytic.csv`。実メッシュは別検査。
- `python -B Tools/ScanAudit.py --original` は白衣の裾5断面を取り除いた現行形状に対してUV端25か所の補正だけを無効化する。補正前は補間行8件、隣接行を含む検査で33件の背景色候補があり、終了コード1を返す。`python -B Tools/ScanAudit.py` で両方0件。
- `python -B Tools/PortraitAudit.py` は6人の顔の前後と襟への補間を検査。3,235,039サンプル中、背景色候補0件。3制服の首の左右端で、表裏の元画像を比べた各色の最大差は2（8ビット）。スキャン範囲は重複を含む。GPUで縮小した結果や影は未確認。

- `python -B Tools/BodyProportions.py` は Head.bin がなければ `available=false` と理由を返す。実データがあれば6人×3制服で頭身・首幅・肩の関節間距離を出力する。通常の `CheckNeck.py` でも `Saved/Release/MeshAudit.json` の `bodyProportions` に格納する。顎は輪郭から選んだ候補点なので実画面で照合する。
- `python -B Tools/RenderingAudit.py` で `Saved/GraphicsOffline/Rendering.json` の `meshTarget` を確認する。対象の描画APIやシェーダー設定が現状と異なる場合は `review-target` を返す。生成箇所の集計から描画回数や実行時のGPU機能は判定できない。

## Windowsでのビルド・撮影・比較

UE 5.8 と Windows のビルド環境があるマシンで、プロジェクト直下から実行する。既存のローカル生成パイプラインを使い、クラウドでのリグ生成を要求しない。

新しい6人の顔は `Art/WardWomenV1.png` と `Art/WardMenV1.png`、`Art/WardMenV2.png` に格納。正面、左右で鏡映した側面、元の背面写真を合成する。人物1・5は女性用の別々の写真を使い、制服とは独立。Build.cmd が Women.py を実行し、専用マテリアル4種と顔写真3枚を追加する。通常撮影は UV2 の側面と UV3 の合成率が表情更新後にも保持されているか確認。従来の半透明肌プレビューは旧マテリアル専用。既存の取り込み履歴や素材が新しい入力と一致しない場合は上書きせずに止まる。

`python -B Tools/TestPortraitProjection.py` で実際の原画の背景とUVを確認する。三角形ごとに頂点、各辺の3点、重心を検査。頭と各投影の寄与がそれぞれ10%以上の時に背景の寄与が10%以上なら不合格。共有点を別々に数える。この検査は一体型モデルのみ。通常版の実データでは、待機・瞬き・投球で目の位置、耳、顎、髪と襟を確認する。

新しい予備モデル用の M_WardFallbackV1_0～2 だけが不足している場合、Build.cmd は既存の頭部や原画を再生成せずに追加する。未生成のまま旧環境で実行したときは M_Neck に戻す。この場合、表裏の色の合成は無効。通常の撮影はリグ付きモデルを対象とし、予備モデルを撮っても通常の合格条件を満たさない。

```powershell
# 初回のビルドから開始し、ソース変更ごとに同じ手順を繰り返す
py -3.10 -B Tools/GraphicsBuildLoop.py --watch
```

1. `Tools/Release.py --local --graphics-preview` が Build.cmd と表情生成、Head.bin の実際の首輪郭、Shippingパッケージ、撮影、通常ゲーム回帰20枚とケース検証、ZIP検証を実行。配布物は Dist、撮影と実行ファイルは `Saved/Release/Ward03-Local-*` に分けて残す。試作を省く単発ビルドは `py -3.10 Tools/Release.py --local`。
2. 既定の撮影は人物180枚、環境21枚、姿勢90枚、施設16枚、手36枚の計343枚。各群の manifest.json と Saved/Screenshots/Windows を確認する。人物は6人×3制服×10視点で、正面・左・背面・右・上・下・待機・歩行・走行・被弾。実装した姿勢、施設、手のうち独立プレビューは本編の動作やマップに未統合。
3. 首は物理輪郭50点の左右端を表裏で別に扱い、各画面で52サンプル照合。位置差0.05cm以内、法線内積0.995以上、UV差0.01画素以内、頂点色一致が必要。UV列のない旧版は再撮影する。ReducedTorso 列だけがない場合は旧通常版として読み込める。数値を満たしても、色の段差・照明・衣服との干渉・顎下の影を実画像で確認する。
4. 引き戸の動作を6人×3制服×3段階の54枚で撮影し、DoorQAに保存する。本編でのFノックはそのまま。ThrowQAには投球姿勢72枚を保存する。さらに同一ビルドで試作を無効・有効を各108枚撮影。DetailBefore と DetailAfter に原寸画像、DetailComparison.json に差分を出力。眉、被弾時の口、走行時の髪・衣服、足首の正面・背面を比較。全画像で差がなければ比較不成立とする。口内・前歯・舌と眉、減衰する袖・ズボン・補助毛束、靴下の縁はQA限定。全身の布・髪の衝突や靴下全体は未実装。さらに同じビルドの通常人物180枚に対し、胴体を軽量化した TorsoQA の180枚を比較し TorsoComparison.json に出力する。切替は画像の違いだけでは判断できないので、両条件の全行に ReducedTorso の記録を要求する。
5. 2回目以降は、直前に成功した拡張ビルドと今回の全10群865枚を同じ構図で照合する。旧拡張版なら共通の685枚か613枚、旧通常ビルドなら共通の343枚を比較し、足りない群を missingFromBaseline に記録する。別枠の通常ゲーム回帰20枚はこの比較に含まない。`Saved/GraphicsBuilds/run-*/` の report.json、build.log、comparison.json に記録。旧版にはEnvironmentMaterials.csvがないため、今回以降のビルドを基準にする。初回から比較する場合は `--baseline "Saved/Release/Ward03-Local-前回の識別子"` を追加する。検証失敗時、またはビルド・比較中に入力変更が起きた場合は比較元を更新しない。失敗後も新しい変更を待つ。出力は自動削除しないため空き容量に注意。
6. 画像を確認して必要な修正を行い、再撮影後に該当IDの判定・根拠を記録する。ファイルの存在、差分値、テスト合格だけでは DONE にしない。監視の終了は Ctrl+C。

## 個別の撮影・計測

以下の `$exe` は上で生成した対象ビルド内の `Windows/Ward.exe` を指す。出力は毎回新しいフォルダを指定する。

```powershell
# 追加表現を個別に切り分ける場合は必要なフラグだけを残す
py -3.10 Tools/VisualQA.py $exe Saved/DetailBefore --detail-shots
py -3.10 Tools/VisualQA.py $exe Saved/DetailAfter --detail-shots --face-details --secondary-motion --socks --baseline Saved/DetailBefore/Saved
py -3.10 Tools/VisualQA.py $exe Saved/SidePart --side-part --detail-shots --baseline Saved/DetailBefore/Saved
py -3.10 Tools/VisualQA.py $exe Saved/BeforeGround
py -3.10 Tools/VisualQA.py $exe Saved/TorsoPreview --torso-preview --baseline Saved/BeforeGround/Saved
py -3.10 Tools/VisualQA.py $exe Saved/AfterGround --ground-preview --baseline Saved/BeforeGround/Saved
py -3.10 Tools/VisualQA.py $exe Saved/LightBefore --environment
py -3.10 Tools/VisualQA.py $exe Saved/LightAfter --environment --light-preview --baseline Saved/LightBefore/Saved
py -3.10 Tools/VisualQA.py $exe Saved/DoorOnly --door
py -3.10 Tools/VisualQA.py $exe Saved/FacilityQA --facility
py -3.10 Tools/VisualQA.py $exe Saved/HandQA --hand
py -3.10 Tools/MeasureResources.py $exe Saved/ResourceQA --resolution 1920x1080 --quality 2
py -3.10 Tools/Benchmark.py $exe --resolution 1280x720 --resolution 1920x1080 --quality low --quality medium --quality high
py -3.10 Tools/Benchmark.py $exe --compare-torso --resolution 1280x720 --resolution 1920x1080 --runs 3
```

- `Tools/MeshAudit.py` は生成済みHead.binの肌と眼球の描画三角形、首50点と隣接範囲を集計。結果は Saved/Release/MeshAudit.json。ポリゴンは削除しない。
- SSSは別試験。通常素材を生成後、UE Editor-Cmdでプロジェクトを指定して `-run=pythonscript -script=Tools/SkinPreview.py -nullrhi -unattended` を実行し、再パッケージする。`Tools/VisualQA.py` の `--skin-preview` と通常人物180枚の `--baseline` を使用。通常素材は上書きしない。
- 低品質では遠距離NPCの顔更新を10Hzまで抑え、24cm以下の静的装飾だけ影無効・23.5m距離カリング。中・高品質は近接30Hz、遠距離15Hz。表情の飛び、背景の突然の消失を確認する。
- WDDMのプロセス別GPUメモリは推定値で、取得不能はnull。CPU累積秒、ワーキングセット、プライベートメモリは別実行で採取し、FPSはBenchmark.pyで独立に計測する。

## 遠景の胴体と首の確認

- 低画質で開始した試合では、NPCがカメラから14.5m以上離れると軽量版を選択し、12.5m以下に近づくと通常版に戻す。中・高画質で開始して低画質に変更した場合、胴体の軽量版は次の試合から利用できる。操作人物と一体型の予備モデルでは使わない。首から肩と名札までの断面は両版で共通。
- `--torso-preview` は同じカメラで比較できるよう人物撮影だけで軽量版を強制する。表示中の面で左右端を含めて52点を計測する。通常は ReducedTorso=0、軽量版は1。首の境界、肩、名札、ボタンや脇のしわを確認する。患者衣の局所的な凹凸は遠景で省く。
- `--compare-torso` は低画質で髪の有無ごとに、通常固定と距離切替を交互に実行する。Bench.csv の45〜284番を比較し、通常固定が全行0、距離切替が1回以上正数であることを確認する。ReducedTorsos は非表示にされていないNPCの切替状態の数。画面内に描かれた数を保証しない。両方で取得できたフレームだけGPU時間を集計する。`Dist/TorsoBenchmark.csv` と実行別フォルダに保存する。差分列は距離切替から通常固定を引いた値。
- 生成済みの頭部は `CheckNeck.py` の `Saved/Release/MeshAudit.json` で確認する。失敗時は checkPassed=false と failureStage を記録する。首50辺の破損に加え、輪郭に接する異常な辺や分離した面を不合格とする。離れた開口や元座標とスロットの向きの不一致は warnings を読み、実モデルを調べる。骨格がないまま数値試験だけで合格にはしない。

## 取り込み履歴と衣服の再検査

- ビルド時に `Surfaces.py` が9枚の原画と取込済み素材の状態を `Saved/WardGenerated/ScanImports-v1.json` に記録する。履歴やUE側の照合情報を確認できない既存素材は `unverified-existing`、読み取れない設定は `null` となる。原画だけ更新され検査が失敗したときは対象のテクスチャをエディタで再インポートして保存し、再度ビルドする。履歴の削除では解決しない。Cook後の圧縮と実GPUメモリは別途確認する。
- 待機・歩行・走行・ダッシュで袖の上端と脇を確認し、投球中は肩の上面と背面も確認する。数値検査で投球中央の袖上端は胴の左右の幅を最大4.120cm超える。奥行き、遮蔽、動作中の食い込みは新しい実画面で判断する。
- 投球のみの撮影は `py -3.10 -B Tools/VisualQA.py "$exe" Saved/ThrowReview --throw-shots`。35フレーム中の9、18、25番と18番の背面を撮る（0始まり）。試験時は肩から肘への方向と目標の内積が0.9999を超えることも要求する。
- 患者衣の前面で4個のボタンと写真の位置、胸ポケット上縁と脇のしわの陰影、首と外周の継ぎ目を比較する。原画はそのままなので、凹凸で陰影が過剰になっていないかも確認する。

## 首・表情の再検査

- 役選択と患者選択の旧画像で首が細く見えたため、接合部の半幅を調整し、肩までは三次曲線で補間した。人物の正面と背面、左右の耳下、被弾時の顎下で襟との段差とくびれを確認する。README掲載の画像は変更前の参考画像であり、最新の撮影結果として扱わない。
- 旧画像5枚と同じ1280×720を基準とする。撮影成功の判定は実際に読み取ったPNG、マニフェスト、撮影条件、首の計測値を照合する。画像の圧縮方法が違ってもRGBが同じなら変化なし。
- Build.cmd は既存の人物素材19件について種類、パス、最小ノード数を検査する。新規生成時には接続と保存の失敗も検出する。既存の全配線とGPUの画質は自動判定しない。
- 個別の頭部DNAがある場合は `py -3.10 Tools/Expressions.py --check` で補正ファイルを読み取り検査できる。欠損、元データより古い補正、不正な頂点番号・数値などは再生成の対象。対象人物がいない場合は検査なしで正常終了。実機での個別リグ合格を意味しない。

## 追加項目の判定方法

- 首と顔の実データは `py -3.10 Tools/CheckNeck.py` で読み取る。Saved/Release/MeshAudit.json の bind は親ボーンを反映した元の位置、首50点への影響、未正規化・重みなしの警告を含む。faceLandmarks は鼻・唇・耳の投影断面で、人物ごとの変形前の値。available が false の場合は測定不能。顔・首の形状が自然という判定は行わない。
- 人物・環境の manifest.json の exposure は8ビット画像での輝度4以下・251以上の比率と1、50、99パーセンタイル。意図的な暗部・照明の白さを考慮して原画像と併読する。環境の materialCache は Part 関数での共有のみ。全材質数や描画コール数とは異なる。
- `--light-preview` は床からの反射光を近似する2灯と自動露出の比較専用。通常プレイは既定の固定露出。撮影までの待機時間やGPUの露出適応による差も確認する。
- 6人と比較用七三分け1種類の髪を WardGroomV2 として別名で生成する。旧版の髪は上書きしない。`--side-part` は人物0のみの比較。既存の補助毛束が合わないため `--secondary-motion` とは別実行。
- 静止時の靴底は床へ合わせている。歩行・走行は姿勢によって最大約12.1cmの補正が必要なため、全身を移動する案は `--ground-preview` に限定。通常プレイでの足の沈み、台車の追従、上下動を実機で判断する。
- 台詞のオプションはセットアップ済みの配布先で `.\FaceEnv\Scripts\python.exe FaceTrack.py --video actor.mp4 --dialogue-wav line.wav --dialogue-delay 0.5 --game Ward.exe`。顔入力と合わせて指定したローカルの整数PCM WAVの音量から顎を動かす。音声を再生・配布しない。音素の判定はしない。動画は一定フレームレートを想定し先頭から、カメラは初回の顔検出から起算する。起動にかかる時間は個別に調整する。
