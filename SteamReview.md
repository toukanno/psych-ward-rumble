# WARD 03 発売前レビュー用原稿

> UE 5.9 統合版は Windows でのビルド、実画面の撮影、物理コントローラーでの操作確認が未実施です。以下の撮影枚数は検査計画です。

## ストア短文案

消灯後、枕が飛び、カートが突っ込み、巨大ハンコが床に「要再提出」を刻む。架空の精神科病棟を舞台に、患者・看護師・医師から主役を選ぶ、ひとり用の3対3アクション。仲間と7点先取を狙おう。

## English controls

Choose Patient (1), Nurse (2) or Doctor (3). Press Tab at the title to select one of four patients. The other five characters are computer-controlled. Score a knockout for one point. Under the standard rules, be first to seven points or lead when the 90-second clock expires.

Move with WASD. Hold Space or left click to throw. Press Left Shift or E for a spinning pillow attack, cart dash or giant stamp, depending on your role. Q switches between overhead and shoulder views. In shoulder view, W moves forward relative to the camera.

As the nurse or doctor, tap the right mouse button (RMB) or LT just before a pillow arrives. You have 0.35 seconds to return one regular pillow. The quilt takes two seconds to recharge. During the director’s patrol, keep moving to dodge incoming attacks. Nobody can start a new attack for 0.8 seconds.

When the curtain closes, the nurse can approach the marked doorway and press F to knock. A successful knock scores a point for staff. If seven seconds elapse first, patients score. This event can be disabled under 密会イベント.

P pauses or resumes. At the title, P opens settings and P or Esc returns. Use the arrows to change settings. Three CPU difficulty levels adjust movement and attack intervals for all five CPU characters. Only CPU staff on Hard use the quilt. Open key bindings with Tab in settings, select an action with Enter and press a new key. Delete restores default bindings. B returns to role selection from pause or results. Esc pauses during play and exits from the pause or results screen. F8 stops optional face capture. The standard launch does not use a camera. The interface is in Japanese.

On the results screen, press V or controller X to watch the selected highlight at 0.75× speed when available. Press V or Esc (controller X or B) to stop playback and return to the results. Press Enter or controller A for a new match. R or controller LB starts a rematch with the same random seed.

## 内容説明案

登場人物は全員、架空の成人。患者と医療スタッフが枕や誇張した小道具で対戦し、命中時には人物が回転しながら吹き飛び、復帰する。病名や治療方法を再現するゲームではない。任意イベントではCPUの患者2人が同室に入りカーテンが閉まる。親密な関係を示唆するが、室内の行為や裸は表示しない。ノックでイベントを中断できる。公開前に年齢区分とストアの内容申告を最終ビルドに合わせる。

## 30秒の映像構成案

|秒|使用候補と編集|
|---|---|
|0〜4|Ward1 と Ward3 の役選択から患者4人へ切り替える。|
|4〜11|Ward6 と同じ俯瞰構図で回転枕を見せ、7点先取の字幕を載せる。|
|11〜18|Ward14 の肩越しからカートの荷崩れ、布団返し、空振りハンコの「要再提出」へつなぐ。|
|18〜25|Curtain と同じ入口でノックし、12個の枕が飛び出す瞬間へつなぐ。|
|25〜30|勝敗から珍プレー再生に切り替え、タイトルで閉じる。|

静止画を使った絵コンテ。実機で動画を撮影し、UIなしのスクリーンショットも別途選ぶ。字幕は英語UI対応と誤認させない。

## 環境と入力

統合前の開発版ではGTX 1070 Tiで1080p、各240フレームを3回ずつ比較した。Groom有効の平均fpsの中央値は67.36、下位1%の中央値は44.21。UE 5.9 統合版の性能は未測定。別GPU・低メモリ機・初回起動でも再測定して最低要件を決める。

ゲームパッドは左スティック移動、右スティック視点、RT攻撃、LT布団返し、A必殺技、Xノック、Y視点、Start停止。結果画面ではXが珍プレー再生、Aが新規対戦、LBが同じ乱数シードでの再戦。物理パッドとSteam Inputを確認するまでストアの対応表示は保留する。

## UE 5.9 実画面の確認計画

Windows で `BuildTest59.cmd` を実行し、専用検査386枚、通常プレイ・メニュー20枚、追加演出6枚の計412枚を検査する。撮影検査後の `Ward03-Review.zip` には顔30枚とプレイ画面26枚の計56枚を収録する。保存先は `Saved/Graphics59/last.json` の `reviewArchive` で確認する。以下の6枚を原寸で確認し、タイミングや入力は実際にプレイして確認する。

| 撮影名 | 実機で確認すること |
|---|---|
| ComicSpill | 看護師のカートが空振りして壁に当たると最大3個の枕が飛び出す。追加ダメージはなく、再戦時に枕が残らない。 |
| ComicPatrol | 院長巡回は練習と密会中には発生しない。1秒の予告後、0.8秒間は移動できるが新しい攻撃は出せない。飛んでいる枕は当たる。 |
| ComicQuilt | 看護師と医師が右クリック（RMB）または LT で患者の通常枕を0.35秒以内に1個だけ返す。威力は14で味方には当たらない。必殺技と返した枕は対象外。再使用は発動から2秒後。 |
| ComicApproved | 巨大ハンコが発動から0.52秒後に着地し、ダメージを与えると「承認済」が読める。 |
| ComicRejected | 着地前に避けると「要再提出」が読める。 |
| ComicReplay | 結果画面の V / パッドの X で1場面を0.75倍速で再生。V・Esc / パッドの X・B で結果に戻り、得点が変わらない。R / LB は従来どおり同じ乱数シードで再戦できる。 |

珍プレーは人物の姿勢や小道具の位置を一時的にメモリへ記録する。次の試合で消去し、練習中は記録しない。動画の書き出しや試合全体の再生には対応していない。オフラインの判定テストに合格しても、実画面・操作・性能は別途確認する。

## 素材台帳

|対象|由来と確認箇所|公開判定前の作業|
|---|---|---|
|顔・肌・目|プロジェクトの人物画像および Tools/Portrait.py|元画像ごとに出典と利用許諾を照合する|
|頭部DNA・Groom|Epic MetaHuman Creatorの個別リグ、生成した毛束|生成データの単体公開を避け、ゲームへの組み込み条件を確認する|
|体と病棟|Source/Ward の生成処理と制作素材|外部モデル、フォント、テクスチャの取得記録とクレジットを確認する|
|表情入力|Tools/FaceTrack.py と初回取得するモデル、依存パッケージ|各バージョンのライセンス・通知文とカメラ利用説明を照合する|
|モーション|CMU Motion Capture Database の歩行、走行、投球。出典はREADME末尾|配布版のクレジットにも謝辞を記載する|
|エンジンと音|UE 5.8 既存版 / UE 5.9 移行候補（未検証）、ゲーム内の効果音生成処理|同梱ライブラリの表記と最終ファイル一覧を照合する|

## 出荷と差し戻し

1. コミット、ZIPのSHA-256、検査JSON、前回の検証済みZIP、設定のバックアップを同じ版名で保管する。
2. 新規フォルダーでZIPを展開する。検証JSONとファイルハッシュの一致、6人の個別リグ、起動、3役、再戦、終了、更新前の設定引き継ぎを確認する。
3. 公開前に権利、内容説明、入力、最低要件を確定し、Steamの非公開テスト環境で起動・更新・オフライン動作を確認する。未確認の項目があれば公開を保留する。
4. 不具合時は対象版と再現条件を記録し、配信を止める。前回合格したビルドIDへ戻し、別フォルダーで前版のハッシュと起動・再戦を再確認する。設定が読めない場合は退避した旧設定をコピーして確認する。Steamでの実運用は未実施。

## 5.9出荷候補との整合
新規ルールは標準7点/90秒、短期3点/45秒、長期10点/120秒。談話室は追加候補。実機で確認できたもののみ販売ページに掲載する。Steamデポ用のステージングは任意の顔追跡用Python/CMDを除外するので、その機能を必須・標準搭載として記載しない。物理パッド、最低動作スペック、新規キャラクターの発売時収録は実機・実素材の確認後に確定。SteamRelease59.md の手順に従い、素材一覧と実際の許諾証拠を対応させる。
