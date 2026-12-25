# WARD 03 / 精神病棟大乱闘

架空の精神科病棟で、消灯後の枕投げが3対3の大乱闘に。患者チームと看護師・医師チームに分かれる、Windows向けの一人用アクションです。プレイヤー以外の5人はCPUが操作します。

![UE5で描画した役の選択画面](Preview.png)

![患者チームの3人](Patients.png)

![肩越し視点の対戦](Shoulder.png)

![俯瞰視点の対戦](Battle.png)

## 遊び方

数字キーで役を選ぶと試合開始。患者は Tab で3人の選択画面を開き、1 で悠、2 で誠、3 で蓮を操作できます。もう一度 Tab を押すと役選択に戻ります。相手のHPをゼロにすると1点入り、吹き飛んだキャラクターは2.5秒後に復帰します。7点先取、または90秒終了時に得点が多いチームの勝ちです。

| キー | 役 | 必殺技 |
|---|---|---|
| 1 | 患者 | 周囲に枕を回転させてまとめて吹き飛ばす |
| 2 | 看護師 | カートで最寄りの相手に突進する |
| 3 | 医師 | 最寄りの相手の頭上から巨大ハンコを落とす |

- WASD で移動。Space または左クリックを押し続けると、最寄りの相手を自動で狙って連射します。
- 左 Shift または E で必殺技。再使用まで6秒です。
- Q で俯瞰視点と肩越し視点を切り替えます。肩越し視点では最寄りの相手にカメラが向き、W で前進、A・D で左右に移動します。接近戦で見づらい場合は Q で俯瞰に戻れます。
- P で一時停止・再開。一時停止中と試合後は B で役を再選択できます。
- 試合後は Enter で再戦。Esc でゲーム終了。

## 顔のトラッキング

通常の Ward.exe はカメラを使いません。表情を操作したい場合は Windows 版の FaceCapture.cmd を使います。Python 3.10 と py ランチャーが必要です。初回だけ pip で専用環境を作り、Google のモデルを取得します。書き込み可能な場所に展開してください。

- Web カメラの場合は FaceCapture.cmd を開いて Y で開始します。顔を正面に向けてください。カメラを終了するにはゲームを閉じます。
- 手元の動画を使うには、動画ファイルを FaceCapture.cmd にドラッグします。最初の顔を追跡し、動画を繰り返し再生して反映します。音声は使用しません。
- 顔を検出すると起動します。選択画面では左端、試合中は自分のキャラクターに反映します。見失った間は通常の表情に戻ります。
- [MediaPipe Face Landmarker](https://ai.google.dev/edge/mediapipe/solutions/vision/face_landmarker/python) で 21 個の表情入力を作り、最新の数値だけを一時ファイルに渡します。映像をファイルに保存したり外部へ送信したりしません。頭の向きはゲーム側で制御します。

## 開発用の起動方法

Windows、Unreal Engine 5.8、Visual Studio 2022 の C++ ゲーム開発ツールと Windows SDK を使用します。UEの場所を変更している場合は各 cmd の UE 変数を調整してください。

1. Build.cmd で WardEditor をビルドします。初回は同じスクリプトが Art フォルダーの PNG を取り込み、Content/Real にテクスチャとマテリアルを作成します。
2. Play.cmd でゲームを起動します。エディタから開く場合は Ward.uproject を開いて Play を押します。マップやキャラクターはプレイ開始時に C++ で生成されます。
3. Package.cmd で Windows Shipping 版を作成します。Dist/Windows フォルダー内の Ward.exe を起動してください。配布用のファイルはフォルダーごと扱います。

## 構成と開発状況

- Source/Ward/WardMode.cpp に病棟、キャラクター、カメラ、操作、CPU、描画と試合進行を実装しています。
- Content/M_Ward.uasset は塗装色、発光、粗さ、金属感を調整するマテリアルです。Tools/Material.py は新規作成用のUE Pythonスクリプトです。
- 患者にはそれぞれ異なる顔の画像と形状パラメータを使っています。歩行、走行、投球の動作には実測データを使い、待機、まばたき、眉、口元、被弾時の反応はゲーム側で制御しています。
- UE 5.8 の MetaHuman Creator と MetaHuman Animator をエディタ向けに有効化しています。Tools/Head.py はローカルの標準顔メッシュ SKM_Face の LOD 2 を読み込みます。初回ビルド後の Content/WardData は配布用パッケージ内に格納し、Git には含めません。再生成する場合は UE の Python 環境で Tools/Surfaces.py を実行します。
- WardRig.inl は人物ごとに RigLogic のインスタンスを作成し、顔の寸法に合わせてバインドポーズを補正します。/Game/Real/WardCast0_Head から WardCast4_Head に個別 DNA がある場合はそれを優先します。ない場合は標準の WardDNA を使用します。顔のキャプチャーを使わないときはゲーム内の反応が入力になります。
- Tools/Portrait.py と WardHair.inl は人物の頭部に沿って5種類の Groom を生成します。毛髪は頭部に固定します。肌のマイクロノーマル、虹彩と白目のテクスチャを使い、左右の眼球を顔から分けて描画します。写真風の顔色、髪の下地や口の内部には投影テクスチャの制約があります。
- 首は標準顔 LOD 2 の断面と胴体の上端を50点で一致させ、頭の回転を首の下端で打ち消します。頭と胴体は別々のメッシュです。素材の違いによる色の境目、肩や足の接地などに改善の余地があります。
- 現時点では1ステージの試作版です。Steamworks、オンライン対戦、コントローラー操作には未対応です。

## Windows 版の生成と検証を自動化する

Python 3.10 と UE 5.8 のビルド環境で AutoRelease.cmd を起動します。未生成の人物の形状を Epic に送信し、ジョイントとブレンドシェイプを含むリグを要求します。Epic がブラウザで本人認証を求めた場合は、その画面でログインします。認証期限切れなどで停止した場合は、同じファイルを再度起動すると保存済みの人物をスキップします。

1. エディタをビルドし、未作成のモデルとマテリアルを生成します。
2. 5人分の顔 DNA が揃い、全ファイルの内容が異なることを確認します。
3. 首の接合部を検査し、新しい作業ディレクトリに Windows 版を作ります。
4. ゲームを画面外で起動し、各人物のリグと顔の変位、試合開始から42秒までの指定フレームの出力を検査します。個別リグ版は標準リグが1人でも使われたら停止します。
5. ZIP の CRC 検査後に Dist/Ward03-MetaHuman.zip と SHA-256 を含む同名の JSON レポートを更新します。処理中は Dist/ReleaseStatus.txt、詳細なログとテスト画面は Saved/Release 内に保存します。外部への公開処理は行いません。

Epic への自動リグ要求を行わずに検証するには、プロジェクト直下で `py -3.10 Tools/Release.py --local` を実行します。標準リグでの動作も許容し、出力名は Ward03-Local.zip になります。検査処理単体のテストは `py -3.10 -B Tools/TestRelease.py` で実行できます。

## 人物ごとの MetaHuman Creator アセット

UE 5.8 用の MetaHuman Creator コアデータが必要です。初回に Build.cmd を実行してください。

- MakeCast.cmd は PC 内で5人の顔のランドマークを調整し、Content/WardCast に編集用アセットを作ります。これらはゲームのパッケージと Git の対象外です。
- MakeCast.cmd cloud は5人の架空の形状を Epic の自動リグサービスに送信します。Epic の本人認証が必要になることがあります。ジョイントとブレンドシェイプを要求し、顔 DNA の書き出しが成功した人物は再実行時にスキップします。5人分の処理が完了すると Windows 版を再構築します。通常のビルドとプレイはクラウドへ送信しません。
- ゲームでは RigLogic の骨変形を LOD 2 に適用します。Creator の全身 Blueprint や細部の補正用モーフターゲット一式は使用しません。エンジン付属の素材、生成済み DNA、Groom は公開リポジトリに含めません。

## モーションデータ

The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF EIA-0196217.

[CMU Graphics Lab Motion Capture Database](https://mocap.cs.cmu.edu/) の 07_01（歩行）、09_01（走行）、113_24（投球）を使用しています。[Bruce Hahne による BVH 変換版のミラー](https://github.com/una-dinosauria/cmu-mocap) から動作の一部を抽出し、ゲーム用に関節角と腕の向きへ変換したデータが Source/Ward/Locomotion.inl です。
動作データを再生成するには 07_01.bvh、09_01.bvh、113_24.bvh を MotionSource に揃え、リポジトリのルートで `node Tools/Capture.cjs` を実行します。通常のビルドには不要です。
