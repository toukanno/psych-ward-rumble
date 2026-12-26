# WARD 03 / 精神病棟大乱闘

> **UE 5.9 統合版**　Windows でのコンパイルと実画面の確認は未実施です。掲載画像は統合前の参考画像です。[移行手順](Upgrade59.md) ／ [実画面の検証](GRAPHICS_RESUME.md) ／ [グラフィック200項目](GRAPHICS_TASKS.md)

架空の精神科病棟で、消灯後の枕投げが3対3の大乱闘に。患者チームと看護師・医師チームに分かれる、Windows向けの一人用アクションです。プレイヤー以外の5人はCPUが操作します。

![UE5で描画した役の選択画面](Preview.png)

![選択できる患者4人](Patients.png)

![肩越し視点の対戦](Shoulder.png)

![俯瞰視点の対戦](Battle.png)

## 遊び方

数字キーで役を選ぶと試合開始。患者は Tab で4人の選択画面を開き、1 で悠、2 で誠、3 で蓮、4 で美咲を操作できます。もう一度 Tab を押すと役選択に戻ります。相手のHPをゼロにすると1点入り、吹き飛んだキャラクターは2.5秒後に復帰します。7点先取、または90秒終了時に得点が多いチームの勝ちです。

| キー | 役 | 必殺技 |
|---|---|---|
| 1 | 患者 | 周囲に枕を回転させてまとめて吹き飛ばす |
| 2 | 看護師 | カートで最寄りの相手に突進する |
| 3 | 医師 | 最寄りの相手の頭上から巨大ハンコを落とす |

- WASD で移動。Space または左クリックを押し続けると、射線が通る相手を優先して連射します。
- 左 Shift または E で必殺技。再使用まで6秒です。
- Q で俯瞰視点と肩越し視点を切り替えます。肩越し視点では最寄りの相手にカメラが向き、W で前進、A・D で左右に移動します。接近戦で見づらい場合は Q で俯瞰に戻れます。
- P で一時停止・再開。一時停止中と試合後は B で役を再選択できます。
- 試合後は Enter で再戦。R は同じ乱数で再戦。Esc は試合中に一時停止、停止中または試合後に終了します。
- タイトルの P（ゲームパッドは START）または一時停止中に上下で項目、左右で値を変更。タイトル設定は P / Esc（START / B）で戻れます。カメラ・文字・色・効果音・連射・密会・練習などを設定できます。練習中は時間と得点で終了しません（通常モードへ戻すと既に7点以上なら試合終了）。密会を無効化・練習へ切り替えた場合、進行中の密会は無得点で中止します。
- タイトル設定・停止中に Tab でキー変更。上下で項目を選び Enter を押して新しいキーを入力。重複キーは登録できません。Delete で一括初期化。Tab または Esc で設定に戻ります。割り当て待機中の Esc は入力取消です。
- CPU難易度は「やさしい / ふつう（従来の速さ・攻撃間隔） / むずかしい」の3段階。味方・敵を含むCPU5人の移動速度と攻撃・必殺技の間隔が変化します。設定は従来と同じ Saved の設定ファイルへ保存します。
- [英語操作説明と配布前の確認表](SteamReview.md) にゲームパッドの割り当て案と未検証の項目をまとめています。

## 消灯後の密会

病棟には301〜306号室があります。成人のCPU患者2人が同じ病室に入り、カーテンが閉まったら制限時間は7秒。看護師は指定された部屋の入口まで行き、F でノックすると医療チームに1点。時間切れなら患者チームに1点です。決着すると入口から枕が12個飛び出します。密会中の室内は映りません。

![病室のカーテンと残り時間](Curtain.png)

## 顔のトラッキング

通常の Ward.exe はカメラを使いません。FaceCapture.cmd はカメラ使用前に確認します。N で通常プレイ、追跡中は F8 で停止します。表情を操作したい場合は Windows 版の FaceCapture.cmd を使います。Python 3.10 と py ランチャーが必要です。初回だけ pip で専用環境を作り、Google のモデルを取得します。書き込み可能な場所に展開してください。

- Web カメラの場合は FaceCapture.cmd を開いて Y で開始します。顔を正面に向けてください。カメラを終了するにはゲームを閉じます。
- 手元の動画を使うには、動画ファイルを FaceCapture.cmd にドラッグします。最初の顔を追跡し、動画を繰り返し再生して反映します。音声は使用しません。
- 顔を検出すると起動します。選択画面では左端、試合中は自分のキャラクターに反映します。見失った間は通常の表情に戻ります。
- [MediaPipe Face Landmarker](https://ai.google.dev/edge/mediapipe/solutions/vision/face_landmarker/python) で 21 個の表情入力を作り、最新の数値だけを一時ファイルに渡します。映像をファイルに保存したり外部へ送信したりしません。頭の向きはゲーム側で制御します。

## 開発用の起動方法

Windows、Unreal Engine 5.9、対応する Visual Studio の C++ ゲーム開発ツールと Windows SDK が必要です。UE の場所が異なる場合は環境変数 WARD_ENGINE にインストール先または Engine フォルダーを指定します。各 cmd は Ward.uproject に指定されたバージョンとの一致を検証します。

1. Build.cmd で WardEditor をビルドします。初回は同じスクリプトが Art フォルダーの PNG を取り込み、Content/Real にテクスチャとマテリアルを作成します。
2. Play.cmd でゲームを起動します。エディタから開く場合は Ward.uproject を開いて Play を押します。マップやキャラクターはプレイ開始時に C++ で生成されます。
3. Package.cmd で Windows Shipping 版を作成します。Dist/UE_5.9/Windows フォルダー内の Ward.exe を起動してください。配布用のファイルはフォルダーごと扱います。

## 構成と開発状況

- Source/Ward/WardMode.cpp に病棟、キャラクター、カメラ、操作、CPU、描画と試合進行を実装しています。
- Content/M_Ward.uasset は塗装色、発光、粗さ、金属感を調整するマテリアルです。Tools/Material.py は新規作成用のUE Pythonスクリプトです。
- 患者にはそれぞれ異なる顔の画像と形状パラメータを使っています。歩行、走行、投球の動作には実測データを使い、待機、まばたき、眉、口元、被弾時の反応はゲーム側で制御しています。
- MetaHuman Creator と MetaHuman Animator をエディタ向けに有効化しています。Tools/Head.py はローカルの標準顔メッシュ SKM_Face の LOD 2 を読み込みます。初回ビルド後の Content/WardData は配布用パッケージ内に格納し、Git には含めません。再生成する場合は UE の Python 環境で Tools/Surfaces.py を実行します。
- WardRig.inl は人物ごとに RigLogic のインスタンスを作成し、顔の寸法に合わせてバインドポーズを補正します。/Game/Real/WardCast0_Head から WardCast5_Head に個別 DNA がある場合はそれを優先します。ない場合は標準の WardDNA を使用します。顔のキャプチャーを使わないときはゲーム内の反応が入力になります。
- Tools/Portrait.py と WardHair.inl は人物の頭部に沿って美咲専用のボブを含む6種類の Groom を生成します。毛髪は頭部に固定します。肌のマイクロノーマル、虹彩と白目のテクスチャを使い、左右の眼球を顔から分けて描画します。写真風の顔色、髪の下地や口の内部には投影テクスチャの制約があります。
- 顔用のV4マテリアルは6人の正面・側面を `Art/WardWomenV1.png`、`Art/WardMenV1.png`、`Art/WardMenV2.png` から読み込み、後頭部は従来のスキャンを使います。初回の `Build.cmd` で新しいマテリアルを追加します。旧版しかない場合もゲームは旧素材で動作しますが、画面検証にはV4が必要です。
- 首は標準顔 LOD 2 の断面と胴体の上端を50点で一致させ、頭の回転を首の下端で打ち消します。頭と胴体は別々のメッシュです。素材の違いによる色の境目、肩や足の接地などに改善の余地があります。
- 現時点では1ステージの試作版です。Steamworks、オンライン対戦は未対応です。コントローラー入力は実装済みですが、物理コントローラーでの検証は未完了です。

## Windowsテスト版を作る

UE 5.9、対応するVisual Studio C++ツール、Windows SDK、MetaHumanの標準顔データ、Python 3.10とPillowを使う。プロジェクトのルートで次を実行する。Pillowを導入済みなら1行目は省略できる。

~~~powershell
py -3.10 -m pip install "Pillow>=10,<12"
.\BuildTest59.cmd
~~~

- 新規作業コピーでの実行を推奨。エンジンの場所を自動検出できない場合は [実機確認手順](GRAPHICS_RESUME.md) を参照。Epicへのリグ作成依頼や外部へのアップロードは行わない。
- 標準リグでも実行できる。EditorとShippingをビルドし、首元・対戦・リプレイ・406枚の撮影・180試合・描画性能を自動検査する。実行状況と終了時のファイルパスは `Saved/Graphics59/last.json`、ビルドログは `Saved/Release/` に残る。
- 撮影検査後に `Saved/Graphics59/<実行ID>/Ward03-Review.zip` ができる。6人の正面・左右45°・左右90°の30枚とプレイ画面20枚を原寸で収録する。実行IDとファイルの場所は `last.json` の `run` と `reviewArchive` で確認できる。
- 成功すると `Dist/TestBuilds/<実行ID>/` にテスト用ZIP、SHA-256照合ファイル、Build.jsonをまとめて作る。配布前に同じ実行先の `GraphicsReview.html` と実機操作を確認する。以前の成功版は実行IDごとに保持する。
- テスターはZIPをすべて展開し、`Windows/Ward.exe` を実行する。操作方法は `Windows/README-JA.txt` を参照。このZIPには顔入力ツール、ログ、デバッグ記号を含めない。

## Windows 版の生成と検証を自動化する

Python 3.10 の環境に `py -3.10 -m pip install Pillow` で画像検査の依存を導入します。プロジェクト指定版の UE は Epic の登録先から探索し、Build.version を照合します。手動指定は環境変数 WARD_ENGINE に Engine フォルダーを設定してください。ビルド環境で AutoRelease.cmd を起動します。未生成の人物の形状を Epic に送信し、ジョイントとブレンドシェイプを含むリグを要求します。Epic がブラウザで本人認証を求めた場合は、その画面でログインします。認証期限切れなどで停止した場合は、同じファイルを再度起動すると保存済みの人物をスキップします。

1. エディタをビルドし、未作成のモデルとマテリアルを生成します。
2. 6人分の顔 DNA が揃い、全ファイルの内容が異なることを確認します。保存済みのキャラクターを再読み込みし、ブレンドシェイプの有無と対応する DNA を Dist/Ward03-Rigs.json に記録します。
3. 首の接合部を検査し、新しい作業ディレクトリに Windows 版を作ります。
4. ゲームを画面外で起動し、各人物のリグと顔の変位、試合開始から42秒までの指定フレームの出力を検査します。個別リグ版は標準リグが1人でも使われたら停止します。
5. ZIP の CRC 検査後に Dist/Ward03-UE5.9-MetaHuman.zip と SHA-256 を含む同名の JSON レポートを更新します。処理中は Dist/ReleaseStatus59.txt、詳細なログとテスト画面は Saved/Release 内に保存します。外部への公開処理は行いません。

Epic への自動リグ要求を行わずに検証するには、プロジェクト直下で `py -3.10 Tools/Release.py --local` を実行します。標準リグでの動作も許容し、出力名は Ward03-UE5.9-Local.zip になります。検査処理単体のテストは `py -3.10 -B Tools/TestRelease.py` で実行できます。

## 人物ごとの MetaHuman Creator アセット

UE 5.9 用の MetaHuman Creator コアデータが必要です。初回に Build.cmd を実行してください。

- MakeCast.cmd は PC 内で6人の顔のランドマークを調整し、Content/WardCast に編集用アセットを作ります。これらはゲームのパッケージと Git の対象外です。
- MakeCast.cmd cloud は6人の架空の形状を Epic の自動リグサービスに送信します。Epic の本人認証が必要になることがあります。ジョイントとブレンドシェイプを要求し、顔 DNA の書き出しが成功した人物は再実行時にスキップします。6人分の処理が完了すると Windows 版を再構築します。通常のビルドとプレイはクラウドへ送信しません。
- ゲームでは RigLogic の骨変形を LOD 2 に適用します。個別頭部の表情補正を高精細メッシュから LOD 2 に転写し、骨変形の前に適用します。体と腕は独自モデルで、Creator の全身 Blueprint は使用していません。エンジン付属の素材、生成済み DNA、Groom は公開リポジトリに含めません。

## 回帰テスト

- `py -3.10 -B Tools/TestRelease.py` は配布物、検査漏れ、古いデータの混入とZIP中断を検証します。`py -3.10 -B Tools/TestFaceTrack.py` は模擬デバイスを使い、実カメラは開きません。
- 個別リグと補正データが生成済みなら `py -3.10 -B Tools/Release.py --verify-cloud` でローカル検証できます。新たなリグ要求は行いません。テストは専用の保存場所で起動し、顔の変位とゲーム内の判定を記録します。
- エディターでプロジェクトを `-game -WardSeries -nullrhi -unattended -nosound` 付きで起動後、`py -3.10 Tools/AnalyzeSeries.py` で90試合の集計を生成します。`py -3.10 Tools/Benchmark.py` は Dist/UE_5.9/Windows の配布版を6回起動して測定します。
- 首の検査は逆回転による位置補償の数値シミュレーションです。陰影や実際のモデルの継ぎ目は別途確認が必要です。

## モーションデータ

The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF EIA-0196217.

[CMU Graphics Lab Motion Capture Database](https://mocap.cs.cmu.edu/) の 07_01（歩行）、09_01（走行）、113_24（投球）を使用しています。[Bruce Hahne による BVH 変換版のミラー](https://github.com/una-dinosauria/cmu-mocap) から動作の一部を抽出し、ゲーム用に関節角と腕の向きへ変換したデータが Source/Ward/Locomotion.inl です。
動作データを再生成するには 07_01.bvh、09_01.bvh、113_24.bvh を MotionSource に揃え、リポジトリのルートで `node Tools/Capture.cjs` を実行します。通常のビルドには不要です。

### エンジン不要の回帰テスト

GitHub Actions の Ward offline checks は Python 3.10 と C++17 を使います。対戦・移動のテストではUE固有の部品をテスト用の軽量実装で置き換えます。

```sh
python -m pip install 'Pillow>=10,<12'
python -B Tools/OfflineGraphicsLoop.py --require-native
```

実際の画面、メニュー操作、試合の回帰検証は Windows の UE 5.9 Shipping 版で `-WardTest` を使う配布検査と、物理コントローラーでの確認が別途必要です。

### UE 5.9 の対戦設定

- 次戦のルール：標準 7点/90秒、短期戦 3点/45秒、長期戦 10点/120秒。従来設定の読み込みに対応。
- 次戦のステージ：病棟 / 談話室（中央広場に左右対称の障害物を配置したプロトタイプ）。
- CPUは回避を追跡経路より優先し、味方が集中する相手を分散する。復帰地点は敵・味方との距離で選ぶ。
- 通常投射物は移動区間で最初の有効な接触を選び、壁・無敵・復帰待ちを考慮する。
- 終了時の `Saved/LastMatch.json` は直近の試合の設定・乱数・結果のみを保存する。操作の完全リプレイではない。
- 新規ステージ、カメラ、ゲームパッド、CPU強度、WardSeries、Shipping ビルドは Windows 実機での確認が必要。
- UE 5.8 / 5.9 は同一PC・GPU・ドライバー・解像度で各版の Benchmark.py を実行し、`python Tools/CompareBench.py <5.8のGroom1080.csv> <5.9のGroom1080.csv>` で中央値を比較する。実測値は未取得。
- 新規キャラクターの仕様案と素材台帳の残作業は ContentPlan59.md を参照。

### Steam出荷候補（UE 5.9 / Windows限定）

`SteamRelease59.cmd` が既存の個別リグを使ってエディター、Shipping、WardTest、合計180試合、1080pの6回測定を実行する。すべて成功した場合のみ、固有フォルダーに候補ZIPと証拠を生成する。実機操作、素材権利、Steam非公開インストールのチェックは別途記録する。Steam向けステージングは `Tools/SteamGate.py` で手動実行し、Steamへの接続・アップロード・公開を行わない。詳細は SteamRelease59.md。

## グラフィックと実機確認

首元は頭と胴体で50点の輪郭を共有し、首を回すときも境界を固定します。遠くの相手は首と肩を残して胴体の三角形を減らします。西棟は背景で、病棟と談話室で対戦できます。

設定は24項目。画質、演出軽減、照明、懐中電灯、映画風、雨を対戦設定と分けて保存します。初回は旧版の NightShift-v1.ini を読み、新しい設定を NightShift-v2.ini に保存します。18項目で旧版を自動判別できない場合は対戦設定を優先します。旧グラフィック版からの初回起動では `-WardLegacyGraphics` で明示できます。

Windowsで `VerifyGraphics59.cmd --watch` を使うと、UE 5.9のビルド、専用386枚と通常プレイ20枚の撮影検査、180試合、性能測定を変更のたびに実行します。途中経過は `Saved/Graphics59/last.json`、成功後の画面一覧は実行先の `GraphicsReview.html` に保存します。設定方法、比較モード、合格条件は [実機確認手順](GRAPHICS_RESUME.md) を参照してください。
