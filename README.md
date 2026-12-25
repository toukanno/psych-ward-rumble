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
- 表情は独自の頂点変形です。Creator のクラウド自動リグ、顔の実写収録、Groom、全身の MetaHuman Blueprint は使用していません。首と肩の継ぎ目、横顔、足の接地は一部簡略化しています。背景の窓外や書類はテクスチャ表現です。
- 現時点では1ステージの試作版です。Steamworks、オンライン対戦、コントローラー操作には未対応です。

## モーションデータ

The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF EIA-0196217.

[CMU Graphics Lab Motion Capture Database](https://mocap.cs.cmu.edu/) の 07_01（歩行）、09_01（走行）、113_24（投球）を使用しています。[Bruce Hahne による BVH 変換版のミラー](https://github.com/una-dinosauria/cmu-mocap) から動作の一部を抽出し、ゲーム用に関節角と腕の向きへ変換したデータが Source/Ward/Locomotion.inl です。
動作データを再生成するには 07_01.bvh、09_01.bvh、113_24.bvh を MotionSource に揃え、リポジトリのルートで `node Tools/Capture.cjs` を実行します。通常のビルドには不要です。
