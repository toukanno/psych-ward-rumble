# グラフィック改善 200項目管理台帳

2026-12-26 / オフライン作業。DONE は実画面・UEテストを確認した場合のみとする。 集計: SOURCE=200, BASE=0, WAIT=0, OPEN=0, DONE=0。
- SOURCE: ゲームコードの変更、検証用の試作、または計測処理の追加。個々の変更範囲は各行に記載。UE未コンパイル・未実画面。
- BASE: 既存の素材や比率、レンダリング設定を維持。既存処理を検査するテストを追加。
- WAIT: UE実行、素材、仕様確認が必要な残作業。
- OPEN: 今回は未改修。
- DONE: 実行検証済み（現時点で0件）。

### 追加検査の読み方

全200項目のオフラインでの根拠を記録した。下記は対象IDをまとめた検査の内訳。各行で実機検証結果を省略した場合も実画面の判定は未実施。描画の品質を合格とする項目はまだない。

| 対象ID | 実行した検査と残る確認 |
|---|---|
| 001–020 | 首50点を18組・7動作・61フレームで数値照合。実頂点座標・ボーン重み・法線・肌色はHead.binとBind.binの生成後に確認 |
| 021–040 | 眼球中心・法線・瞬き・表情・毛穴UVを数値試験。口内と眉はテスト形状、鼻・唇・耳は合成面の計測、顔入力は模擬。予備モデルは正面・横顔・後頭部の原画を2,417,226サンプルで検査。実頭部と音声同期は保留 |
| 041–060 | 3制服×6人物の体型差・合成頭部の頭身、袖上端、靴底、独立手モデルを数値試験。体格の自然さ、手の本編統合は保留 |
| 061–080 | 患者衣の前面の起伏と外周を検査し、ボタン・ポケット・足元を原画で照合。毛根補間・布の減衰は数値検査、髪の生成は模擬UEのみ。材質・揺れ・貫通は保留 |
| 081–100 | 歩行・走行1,980条件、引き戸1,098条件、補間曲線と回転の境界を試験。足の補正、着座、寝返り等はQA専用、実プレイの感触は保留 |
| 101–140 | 6室の床・間仕切り・家具を配置式の再生で検査。素材生成や撮影処理には模擬データを使用。小物の外観、独立施設の本編統合は保留 |
| 141–180 | DX11設定、演出・オプション、輝度分布の集計、カメラ交差を検査。光・反射・霧・雨・点滅・明暗の実画面は保留 |
| 181–200 | 描画対象の設定、9枚の原画寸法、模擬UEでの取込履歴、ベンチ集計、生成物の欠損、比較、再実行、配布失敗時の処理を検査。実GPU値・ビルド・撮影・全体回帰は保留 |

### 検証範囲

- 今回の変更後は全項目ともWindows版のコンパイル、実モデルでの撮影、画質判定は未実施。WAIT が0でも SOURCE に部分実装・計測のみ・検証専用の試作が含まれる。SOURCE 200件は画質改善の合格数ではない。実画面での合格数は0件。
- 下表のファイル名は Source/Ward、Tools、Config またはリポジトリ直下からの参照。QA用の専用画面に出る実装は通常プレイに反映されない。
- 元の制服3枚の拡張サンプル範囲で背景色候補33件から0件。白衣裾の不要な5断面を除いた同じ形状でUV補正の有無を比較。通常行342,480、補間行1,208,918、隣接行を含めた範囲1,559,636サンプルで各0件。範囲には重複がある。
- 顔6人の前後12区間と襟6区間は計3,235,039サンプルで背景色候補0件。数値はCPU側の投影範囲検査。GPUのミップマップ、陰影、動作中の外観は未判定。再現方法は GRAPHICS_RESUME.md を参照。

### 旧画面から確認した首元の課題

README 掲載の [役選択](Preview.png) と [患者4人](Patients.png) では、顎から首へ急に細くなり、肩の手前で急に広がって見える。[肩越し](Shoulder.png) では襟の背面、[俯瞰](Battle.png) と [カーテン](Curtain.png) では遠景の見え方を確認した。5枚は修正前からある資料。新旧の画質判定には利用していない。

- 6人の半幅は原画の座標で32、30、35、36、32、30に仮調整。制服を替えても同じ人物の幅を維持する。首の長さと身長は変更なし。肩の225行で元の形状に戻す。
- 3制服の左右6端点で、表裏の原画の同じ接合位置を比較した。RGB各チャンネルの絶対差の最大値は、旧設定の制服別8、18、6から各2へ減少。補間、圧縮、光源が加わった際は新しい背面・左右・被弾時の画像で確認が必要。

## 首元・頭部

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 001 | 頭部と首のメッシュの継ぎ目 | SOURCE | 首50辺と隣接面の破損を検査し、別の開口と区別。合成頭部の欠損・重複・分離扇は失敗、離れた開口は警告。生成した通常・軽量の胴と頭側の理論値を1,872点で照合。実Head.bin待ち ／ `TestAnatomy.cpp`・`WardSeam.h`・`MeshAudit.py`・`CheckNeck.py`・`TestBodyProportions.py` |
| 002 | 首の長さ | SOURCE | 身長とジョイント高を同じ尺度に統一。18組×50点で輪郭の高さが一致、長さ自体は維持 ／ `WardSeam.h`・`TestSeam.cpp` |
| 003 | 首の太さ | SOURCE | 頭・喉・胴で人物別の幅を共有。18組の接合部直径は8.112〜10.475cm、輪郭を数値照合。予備モデルの女性は喉の幅を約7%縮小。実画面での体格バランスは保留 ／ `WardSeam.h`・`TestSeam.cpp` |
| 004 | 首と肩の接続 | SOURCE | 首から肩の実測断面まで曲線補間。18組で5行ごとの半幅変化は最大2.984cmから2.365cmに減少 ／ `WardSeam.h`・`TestSeam.cpp` |
| 005 | 頭部と首の肌色 | SOURCE | 頭と胴に同じ誤色が付いても検出するよう基準色と比較。透明・一様白の誤値を単体試験で拒否。撮影待ち ／ `WardSeam.h`・`VisualQA.inl`・`TestSeam.cpp`・`TestAnatomy.cpp` |
| 006 | 首元のテクスチャ境界 | SOURCE | 予備モデルの胴は左右の端で前後の写真を半分ずつ合成。顔は独立した横顔を使用。全員で服に写る顎の位置を本人の首で覆い、3制服ごとに襟で投影が終わることを検査。通常モデルは全周で両面差と基準UVとの差を検査。双方同じ0.5画素のずれを検出。撮影時許容差0.01画素 ／ `WardSeam.h`・`VisualQA.inl`・`TestSeam.cpp`・`TestAnatomy.cpp`・`Surfaces.py`・`TestMaterials.py`・`WardMode.cpp` |
| 007 | 首のボーン位置 | SOURCE | 首と頭のボーン候補の親子関係・位置・回転と首50点への影響を監査。模擬データで検証、実Bind.bin待ち ／ `BindAudit.py`・`WardRigGuard.h`・`TestRigGuard.cpp`・`CheckNeck.py` |
| 008 | 頭部回転時の変形 | SOURCE | 6人物×3制服×7動作×61フレーム×50点の逆回転の数値検査に合格。実Head.binでの確認待ち ／ `CheckNeck.py`・`VisualQA.inl` |
| 009 | 首元のメッシュ貫通 | SOURCE | 接合ギャップ0.05cm以下の検査、衣服全体は目視待ち（UE未検証） ／ `CheckNeck.py`・`VisualQA.inl` |
| 010 | 頭部と胴体の法線 | SOURCE | 輪郭で解析法線を共有し、胴の左右端では表裏とも共通の接線を使用。接合部52サンプルの法線内積0.995以上を要求 ／ `WardSeam.h`・`VisualQA.inl`・`TestSeam.cpp` |
| 011 | 鎖骨の形状 | SOURCE | 首接合リング外の鎖骨の微小な連続起伏（UE未検証） ／ `WardBodyData.h`・`TestPose.cpp` |
| 012 | 胸鎖乳突筋 | SOURCE | 首前側・側面の微小な筋肉起伏、接合点は固定（部分対応、UE未検証） ／ `WardBodyData.h`・`TestPose.cpp` |
| 013 | 喉周辺の形状 | SOURCE | 喉中央の微小な起伏、接合点は固定（部分対応、UE未検証） ／ `WardBodyData.h`・`TestPose.cpp` |
| 014 | 後頭部から背中への接続 | SOURCE | 予備モデルの顎とうなじを別々に補間。まとめ髪の耳下で原画の水平移動を1行5画素未満に制限して検査。通常モデルは後頭部と襟の境界を逆回転で固定。首50点の位置と表裏の原画を検査、陰影は背面撮影待ち ／ `WardMode.cpp`・`WardRig.inl`・`CheckNeck.py`・`PortraitAudit.py`・`TestAnatomy.cpp` |
| 015 | 顎下の影 | SOURCE | 予備モデルで顔全体に掛かっていた襟の影を顎下から徐々に適用。顎下の隣接断面の最大前後差を2.370cmから0.106cmに低減。影は実機確認待ち ／ `WardMode.cpp`・`WardRig.inl`・`TestAnatomy.cpp` |
| 016 | 襟と首の隙間 | SOURCE | 襟上の肌を制服別に指定。6区間の襟へのUV補間で背景色候補0。立体的な隙間は実画面待ち ／ `WardSeam.h`・`PortraitAudit.py` |
| 017 | 首のスキニングウェイト | SOURCE | 首の逆回転の重みを独立化。非有限の重みを拒否し、合計1.001超を比例補正。合成データで検査、実ボーンは生成待ち ／ `WardMode.cpp`・`BindAudit.py`・`WardRigGuard.h`・`TestRigGuard.cpp` |
| 018 | 首を傾けた際の崩れ | SOURCE | 傾きに合わせて位置と法線を逆回転。7動作の50点で位置差を照合、動作中の皮膚の伸びは未確認 ／ `WardMode.cpp`・`CheckNeck.py`・`TestGraphics.py` |
| 019 | 首元のLOD | SOURCE | 遠景でも首50点と肩、名札までの全頂点を維持。表裏各26点×18組で位置・UV・色・法線の936組が一致。片側欠損時の切替抑止も試験。撮影時に軽量版の三角形数減少を検査、実測待ち ／ `WardTorsoLOD.h`・`TestTorsoLOD.cpp`・`VisualQA.inl`・`TestAnatomy.cpp` |
| 020 | 全キャラクター360度確認 | SOURCE | 6人×3制服×10視点で検査するコード。連続回転中の全角度は未評価 ／ `WardSeam.h`・`VisualQA.inl`・`TestSeam.cpp` |

## 顔・表情

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 021 | 顔の左右バランス | SOURCE | 左右の目に頭部と同じ人物別スケールを適用。18組で中心の対称性を検査し、予備モデル6人を6方向からCPU描画。UE未確認 ／ `WardExpression.h`・`TestExpression.cpp`・`WardPortrait.h`・`TestAnatomy.cpp`・`TestPortraitProjection.cpp` |
| 022 | 目の位置 | SOURCE | 眼球にも奥行き・幅・高さ変換を適用、頭の変形後の回転中心を左右別に固定。リグ用の式で新しい瞳12個の中心とのずれが3画素以内 ／ `WardMode.cpp`・`WardExpression.h`・`TestExpression.cpp`・`WardPortrait.h`・`TestAnatomy.cpp`・`TestPortraitProjection.cpp` |
| 023 | 眼球の大きさ | SOURCE | 回転による眼球の伸縮を防止。中心からの距離を数値検査。元のサイズの良否は実画像待ち ／ `WardExpression.h`・`TestExpression.cpp` |
| 024 | 瞳の質感 | SOURCE | 虹彩UVの端を制限し反対側からのにじみを抑制。角膜法線を頭部の非一様変形に合わせた ／ `WardMode.cpp`・`WardExpression.h`・`TestExpression.cpp` |
| 025 | まぶたの形状 | SOURCE | リグがない場合の上下まぶたと写真UVを閉眼に追従。実際のリグ動作は別途確認 ／ `WardMode.cpp`・`TestExpression.cpp` |
| 026 | 瞬き | SOURCE | 30/15/10Hz相当の各100開始位相で閉眼区間を数値検査。長いフレーム遅延時は実測待ち ／ `WardExpression.h`・`TestExpression.cpp` |
| 027 | 鼻の立体感 | SOURCE | 原型の鼻の突出量と半値幅を計測する処理を追加。予備モデルは鼻筋・鼻先を局所的に隆起。実頭部は形状維持、生成待ち ／ `FaceLandmarks.py`・`TestFaceLandmarks.py`・`WardPortrait.h`・`TestAnatomy.cpp`・`TestPortraitProjection.cpp` |
| 028 | 唇の厚さ | SOURCE | 唇3断面の上下の峰の間隔・突出量を計測。予備モデルは上下の唇を別々に隆起。実頭部で厚みは未判定 ／ `FaceLandmarks.py`・`TestFaceLandmarks.py`・`WardPortrait.h`・`TestAnatomy.cpp`・`TestPortraitProjection.cpp` |
| 029 | 口内モデル | SOURCE | QA限定。変形に追従する口内と舌のメッシュを試作。実際の開閉時の露出と貫通は未確認 ／ `WardFaceDetails.inl`・`TestFaceDetails.cpp` |
| 030 | 歯の質感 | SOURCE | QA限定。前歯6本とエナメル質の色・粗さを試作。歯列全体や透過表現は未実装 ／ `WardFaceDetails.inl`・`TestFaceDetails.cpp` |
| 031 | 耳の形状 | SOURCE | 左右の耳の突出量・半値幅・左右間隔を計測。予備モデルでは耳を隆起させ側面写真を投影。実頭部は造形維持、描画待ち ／ `FaceLandmarks.py`・`TestFaceLandmarks.py`・`WardPortrait.h`・`TestAnatomy.cpp`・`TestPortraitProjection.cpp` |
| 032 | 眉毛の密度 | SOURCE | QA限定。顔への追従点から人物別の眉毛束を生成。実画像との二重眉・浮きの確認待ち ／ `WardFaceDetails.inl`・`TestFaceDetails.cpp` |
| 033 | 肌の毛穴 | SOURCE | 従来素材の毛穴UVを対称に補正。新素材はUV2を横顔に使い、微細な凹凸は原画のみ。実機で比較待ち ／ `WardExpression.h`・`TestExpression.cpp`・`Women.py`・`TestWomen.py` |
| 034 | 肌のラフネス | SOURCE | 新しい4素材は粗さ0.74で統一。模擬UEで接続と保存失敗を試験、照り返しは実機待ち ／ `Portrait.py`・`Surfaces.py`・`Women.py`・`TestWomen.py` |
| 035 | 皮膚の半透明表現 | SOURCE | 首素材を複製するSSS比較用ジェネレーター。通常プレイ無効。実材質生成・色比較待ち ／ `SkinPreview.py` |
| 036 | 表情変化時の崩れ | SOURCE | 不正な関節出力時の復帰、表情生成失敗時に旧データの誤利用を防止。合成データと模擬UEで確認 ／ `WardRig.inl`・`BakeFaces.py`・`Expressions.py`・`TestExpressions.py` |
| 037 | 疲労時の表情 | SOURCE | HPと経過時間による眉・目・呼吸の疲労表情（UE未検証） ／ `WardMode.cpp`・`WardRig.inl` |
| 038 | 緊張時の表情 | SOURCE | 投球準備に眉と顎を連動。操作人物とNPCの発射タイミングを個別に数値検査 ／ `WardExpression.h`・`TestExpression.cpp` |
| 039 | リップシンク | SOURCE | 任意の台詞WAVの音量を顎だけに反映。21チャンネルの不正値を一括棄却。模擬入力テスト済、音素認識と再生なし ／ `FaceTrack.py`・`TestFaceTrack.py`・`WardRig.inl` |
| 040 | 無表情時の自然さ | SOURCE | 待機時は被弾の影響を解消し、呼吸の小さな上下動を残す。視線の左右反転を抑制 ／ `WardMode.cpp`・`TestExpression.cpp` |

## 体格・人体

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 041 | 頭身 | SOURCE | 髪を除く頭頂と顎の候補から頭身を計算。合成頭部を使い18組でC++の高さと照合。生成した通常・軽量の胴と頭側の理論値を1,872点で照合。実Head.bin待ち ／ `TestAnatomy.cpp`・ `BodyProportions.py`・`TestBodyProportions.py` |
| 042 | 肩幅 | SOURCE | 6人物別の肩幅、関節位置と胴の連動。首リング不変（UE未検証） ／ `WardBodyData.h`・`TestPose.cpp` |
| 043 | 胸部 | SOURCE | 6人物別の胸部の奥行きと幅（UE未検証） ／ `WardBodyData.h`・`TestPose.cpp` |
| 044 | 背中 | SOURCE | 背面の左右端に正面と同じ接線を設定。6人×3制服の軽量表示でも左右位置を照合。背中の陰影は実画面待ち ／ `WardMode.cpp`・`WardBodyData.h`・`TestTorsoLOD.cpp` |
| 045 | 腰の位置 | SOURCE | 制服・左右別に654行の腰軸を補間。医師の白衣の下は対応断面が無いため既存の左右62を維持 ／ `WardApparel.h`・`TestApparel.cpp` |
| 046 | 腕の長さ | SOURCE | 肩・肘・手首の実断面に投球時の基準方向を合わせ、腕の長さを検査 ／ `WardApparel.h`・`TestApparel.cpp` |
| 047 | 上腕の太さ | SOURCE | 袖の245〜259行の外縁を最大約1cm内側へ。通常動作4,032条件で上端の横方向の突出なし。投球中央306条件では最大4.120cm残る。投球72構図で袖と首の画角を計算 ／ `WardShoulder.h`・`TestShoulder.cpp` |
| 048 | 肘の形状 | SOURCE | 身長と制服の肘位置に合わせて曲げを補間。関節寸法を数値照合、曲げたときの距離保存はUE内の試験待ち ／ `WardMode.cpp`・`TestApparel.cpp`・`QA.inl` |
| 049 | 手首の接続 | SOURCE | 手首の断面奥行きを580–640行で連続補間、C++数値試験済み。実メッシュ目視待ち（部分対応、UE未検証） ／ `WardBodyData.h`・`TestPose.cpp` |
| 050 | 手の大きさ | SOURCE | 6人物別の手幅補間。独立した指付きの手はプレビュー専用で、ゲーム本編へのフィットは未実施 ／ `WardBodyData.h`・`TestPose.cpp` |
| 051 | 指の長さ | SOURCE | 6体型の独立手モデル試作、指の長さをC++数値検証。既存の手へのフィット未実施（部分対応、UE未検証） ／ `WardHandData.h`・`HandQA.inl` |
| 052 | 指関節 | SOURCE | 指ごとの2/3関節、開き・緩み・握りの試作と長さ保存検証。本編スキンウェイト未適用（部分対応、UE未検証） ／ `WardHandData.h`・`HandQA.inl` |
| 053 | 爪 | SOURCE | 遠位関節に追従する爪の独立形状試作、36枚の手QA。実際のゲーム用手モデルへの統合待ち（部分対応、UE未検証） ／ `WardHandData.h`・`HandQA.inl` |
| 054 | 脚の長さ | SOURCE | 腰・膝の横軸を断面に合わせ、脚の長さと床からの高さを数値検査 ／ `WardApparel.h`・`TestApparel.cpp` |
| 055 | 膝の形状 | SOURCE | 連続スキニングの膝、重複キャップを除去 ／ `Profiles.inl`・`WardMode.cpp` |
| 056 | 足首 | SOURCE | 靴と足首の形状を滑らかに補間（部分対応、UE未検証） ／ `Profiles.inl`・`WardMode.cpp` |
| 057 | 足の大きさ | SOURCE | 各制服の両足に原画像の幅に沿った靴底2断面を追加。靴の寸法と接地を計算で確認 ／ `WardApparel.h`・`TestApparel.cpp` |
| 058 | 年齢別の体格 | SOURCE | 6人×3制服で肩関節間の距離・首幅・頭身の比較計測を追加。年齢の推定や設定変更は行わず、年齢に合う体格かは目視待ち ／ `BodyProportions.py`・`TestBodyProportions.py` |
| 059 | 人物別シルエット | SOURCE | 人物別の幅に合わせ肩・肘・腰・膝の横軸を補正。6人の輪郭差を数値検査 ／ `WardApparel.h`・`WardBodyData.h`・`TestApparel.cpp` |
| 060 | 全身プロポーション検証 | SOURCE | 待機・歩行・走行の全身撮影を用意。6人物×3制服の体格差は実画面待ち ／ `WardMode.cpp`・`VisualQA.inl` |

## 衣服・髪

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 061 | 患者衣の生地 | SOURCE | 原画の縦縞を維持し前身頃を局所分割、起伏に合わせて法線を補正。試験面の外周232辺は不変。布の質感は目視待ち ／ `WardFabric.h`・`TestFabric.cpp`・`TestApparelScans.py` |
| 062 | 患者衣の襟元 | SOURCE | 患者衣の首境界を正面197行・背面181行の肌に合わせ、頂点色・粗さを共有 ／ `WardSeam.h`・`PortraitAudit.py` |
| 063 | 衣服と皮膚の貫通 | SOURCE | 首の固定化と膝の重複面除去（全衣服は未検証） ／ `WardMode.cpp` |
| 064 | 袖口 | SOURCE | 袖・脚の表裏で端の接線を共有。15,240組の法線の最小内積が0.990748から1.000000へ。UVの背景混入も検査 ／ `WardBodyData.h`・`TestShoulder.cpp`・`ScanAudit.py` |
| 065 | 衣服のシワ | SOURCE | 患者衣の脇のしわ1本に山と谷を加え、高さと法線を検査。全身のしわと動作中の陰影は保留 ／ `WardFabric.h`・`TestFabric.cpp` |
| 066 | 縫い目 | SOURCE | 胸ポケット上縁と前立てに起伏を追加。上縁8点の原画の明暗と位置を照合。他の縫い目は未調整 ／ `WardFabric.h`・`TestApparelScans.py` |
| 067 | ボタン | SOURCE | 原画のボタン4個の位置で布面を持ち上げ、形状と近傍の濃淡を検査。別部品は増やさず、実画面の陰影は保留 ／ `WardFabric.h`・`TestFabric.cpp`・`TestApparelScans.py` |
| 068 | 衣服の使用感 | SOURCE | 襟・肌を避けた胴体布の微細な色ムラ（部分対応）（UE未検証） ／ `WardMode.cpp` |
| 069 | 衣服物理 | SOURCE | QA限定。歩行・被弾に応じた袖とズボンの減衰振動。半袖では前腕固定。布同士の衝突計算なし ／ `WardSecondary.inl`・`TestSecondary.cpp` |
| 070 | 看護師制服 | SOURCE | 看護師の名札、袖・膝の変形、腕のUV端を補正。短い袖の動きはQA限定 ／ `WardScan.h`・`Profiles.inl`・`ScanAudit.py` |
| 071 | 医師白衣 | SOURCE | 白衣の裾で両脚間の背景に落ちる5断面を除去。首の背面は襟を避け176行を参照。裾の形状は実画面待ち ／ `WardScan.h`・`Profiles.inl`・`ScanAudit.py` |
| 072 | 職員名札 | SOURCE | 職員の名札を胸の9列目に沿って回転。2制服×6人×2密度で表面の最小余裕は検査点で−2.50mmから＋2.84mmへ。見え方は未確認 ／ `WardBadge.h`・`WardMode.cpp`・`TestTorsoLOD.cpp` |
| 073 | 靴の質感 | SOURCE | 靴底側の未使用テクスチャ範囲を追加投影。左右前後計12面で背景色混入なし。粗さは実画面待ち ／ `WardApparel.h`・`TestApparelScans.py` |
| 074 | 靴底 | SOURCE | 最終断面から靴底を補い静止時の床の隙間約0.8〜1.1cmを理論上0に修正 ／ `WardApparel.h`・`TestApparel.cpp` |
| 075 | 靴下 | SOURCE | QA限定。足首の3断面から制服別に靴下の縁を生成。膝に追従。足全体の靴下は未実装 ／ `WardMode.cpp`・`TestSeam.cpp` |
| 076 | 髪の生え際 | SOURCE | 生え際の1cmで毛の太さを補間。毛根の太さと毛先の減衰を数値検査。生成待ち ／ `WardScalp.h`・`WardHair.inl`・`TestScalp.cpp` |
| 077 | 髪と頭皮の隙間 | SOURCE | 頭皮の変形後に三角形上で毛根を補間し、補助毛束も同じ変換に統一。模擬三角形の面上に収まることを検査 ／ `WardScalp.h`・`WardSecondary.inl`・`TestScalp.cpp` |
| 078 | 髪の揺れ | SOURCE | QA限定。根元を固定した補助毛束の毛先を減衰振動させる。Groom本体のシミュレーションは未実装 ／ `WardSecondary.inl`・`TestSecondary.cpp` |
| 079 | 髪の光沢 | SOURCE | 髪の粗さを人物ごとに0.43〜0.52に設定。既存素材を残し別名生成。模擬APIで検査、光沢は未判定 ／ `Groom.py`・`TestRendering.py` |
| 080 | 髪型追加 | SOURCE | 人物0の七三分けをQA専用で追加。7種類の生成・再利用・欠損時の補完を模擬検証 ／ `WardHair.inl`・`Groom.py`・`TestRendering.py` |

## アニメーション

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 081 | 待機動作 | SOURCE | 待機時の呼吸に連動して頭をわずかに動かし被弾時は減衰。周期試験済み ／ `WardExpression.h`・`WardMode.cpp`・`TestExpression.cpp` |
| 082 | 呼吸動作 | SOURCE | 試合と待機で呼吸周期を分け、顎と首の角度を同じ呼吸位相に統一 ／ `WardExpression.h`・`TestExpression.cpp` |
| 083 | 歩行 | SOURCE | 歩行周期を正規化し、66フレーム×18組で足の最下点と肩を数値検査。足の接地補正は試験用 ／ `Locomotion.inl`・`WardMode.cpp`・`TestApparel.cpp`・`TestShoulder.cpp` |
| 084 | 走行 | SOURCE | 走行周期を正規化し、44フレーム×18組で足元と肩を数値検査。歩行からの移行の見た目は未確認 ／ `Locomotion.inl`・`WardMode.cpp`・`TestApparel.cpp`・`TestShoulder.cpp` |
| 085 | 方向転換 | SOURCE | 通常旋回を秒720度以内で最短方向に補間。±180度境界、投球・突進時の即時照準を数値検査 ／ `WardCamera.h`・`TestCamera.cpp` |
| 086 | 歩行の足滑り | SOURCE | 体格スケールに合う接地高さ・位相補間（IKはなし） ／ `Locomotion.inl`・`WardMode.cpp` |
| 087 | 床への接地 | SOURCE | 静止時は靴底を接地。歩走1,980条件中1,903条件で補正が必要。最大12.144cmのため動的補正はQA限定、通常時のめり込みは要確認 ／ `WardApparel.h`・`TestApparel.cpp` |
| 088 | 腕振り | SOURCE | 曲げ面の連続性と同一姿勢の再計算省略 ／ `Locomotion.inl`・`WardMode.cpp` |
| 089 | 首振り | SOURCE | 頭の左右回転を首の下端で打ち消し、左右60度の数値試験で接合位置を照合。実際の首のねじれは未確認 ／ `WardMode.cpp`・`WardRig.inl`・`CheckNeck.py` |
| 090 | 視線追従 | SOURCE | 有効な相手の方向から視線を補正。左右の対称性と補正幅4.05度以内を検査。実際の目線は未確認 ／ `WardMode.cpp`・`WardExpression.h`・`TestExpression.cpp` |
| 091 | 頭部回転範囲 | SOURCE | 背後の対象への眼球回転を減衰。首の逆回転と視線の角度境界を検査。頭自体の可動域は維持 ／ `WardExpression.h`・`TestExpression.cpp`・`CheckNeck.py` |
| 092 | 着席 | SOURCE | オリジナル補間キー3点の着席姿勢（QAプレビューのみ）（UE未検証） ／ `WardPoseData.h`・`VisualQA.inl` |
| 093 | 立ち上がり | SOURCE | オリジナル補間キー3点の立ち上がり姿勢（QAプレビューのみ）（UE未検証） ／ `WardPoseData.h`・`VisualQA.inl` |
| 094 | ベッドに横になる | SOURCE | オリジナル横臥姿勢（QAプレビュー用ベッド）（UE未検証） ／ `WardPoseData.h`・`VisualQA.inl` |
| 095 | 寝返り | SOURCE | オリジナル寝返り姿勢（QAプレビューのみ）（UE未検証） ／ `WardPoseData.h`・`VisualQA.inl` |
| 096 | ドアを開ける | SOURCE | QA限定で引き戸を28cm滑らせる。6人×3制服で手の中心と取っ手を結ぶ腕の長さを61位相で検査。54枚の撮影処理、本編はFノックのまま ／ `WardDoor.h`・`DoorQA.inl`・`TestDoor.cpp` |
| 097 | 物を拾う | SOURCE | オリジナル拾う動作（QAプレビュー用小物）（UE未検証） ／ `WardPoseData.h`・`VisualQA.inl` |
| 098 | 驚く | SOURCE | 被弾から約0.04秒で目・眉・顎と首の反応を最大にし、タイマー終了時に復帰。驚き専用イベントなし ／ `WardExpression.h`・`TestExpression.cpp` |
| 099 | モーション間の遷移 | SOURCE | 速度による歩行・走行の連続混合 ／ `Locomotion.inl`・`WardMode.cpp` |
| 100 | 複数アニメーションの破綻 | SOURCE | 膝と肘を独立して変形、回帰テストを追加 ／ `Locomotion.inl`・`WardMode.cpp` |

## 病室・病棟

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 101 | 壁材 | SOURCE | 間仕切りに腰壁を密着、側面の巾木を壁に接続。6室の配置式で寸法を検査 ／ `Bays.inl`・`WardInterior.h`・`TestInterior.py` |
| 102 | 壁紙の経年劣化 | SOURCE | オリジナル壁面摩耗のRGBA生成（UE未検証） ／ `WearTexture.py`・`Atmosphere.py` |
| 103 | 床材 | SOURCE | 西側で300cm不足していた床下地をタイルの全範囲に合わせ、目地を2mmに調整 ／ `WardMode.cpp`・`WardInterior.h`・`TestInterior.cpp` |
| 104 | 天井ディテール | SOURCE | 蛍光灯と換気口を天井面に合わせ、天井下の空隙を修正。配置式で高さを確認 ／ `WardInterior.h`・`TestInterior.cpp` |
| 105 | 病室ドア | SOURCE | 開いた状態のスライド扉パネル（UE未検証） ／ `WardMode.cpp` |
| 106 | ドアノブ | SOURCE | 通路外にスライド扉の取っ手を追加（UE未検証） ／ `WardMode.cpp` |
| 107 | 病室番号 | SOURCE | 301〜306の6室の番号を廊下に向け、表示位置が札の表面から2cm手前であることを検査。字幅と可読性は未確認 ／ `Bays.inl`・`TestInterior.cpp` |
| 108 | ベッド | SOURCE | 6床の側縁に長さ203cmの部材を12本配置。寝具との寸法関係を配置式で照合 ／ `WardMode.cpp`・`TestInterior.cpp` |
| 109 | マットレス | SOURCE | マットレスを104×206cmに調整。ベッド枠や柵の重なりを減らし、内寸を検査 ／ `WardInterior.h`・`TestInterior.cpp` |
| 110 | シーツのシワ | SOURCE | 病室6床のシーツに起伏を追加し1メッシュに統合。外周の高さ、毛布との重なり、法線、起伏−4.8〜＋8.7mmを数値検査。質感は目視待ち ／ `WardLinen.h`・`Bays.inl`・`TestLinen.cpp` |
| 111 | 枕 | SOURCE | 枕本体6個に球状の端12個を付け、寝具への接地と収まりを検査。実際の丸みは未確認 ／ `WardMode.cpp`・`Bays.inl`・`TestInterior.cpp` |
| 112 | カーテン透過 | SOURCE | 部分対応：プライバシーを維持した布の逆光風マテリアル。透過させない（UE未検証） ／ `Atmosphere.py`・`WardMode.cpp` |
| 113 | 窓ガラス | SOURCE | 部分対応：既存窓画像を維持し半透明光沢レイヤー（UE未検証） ／ `Atmosphere.py`・`WardMode.cpp` |
| 114 | 窓枠 | SOURCE | 窓9面のうち側窓4面で縦枠、長さ1010cmの横枠、窓台の位置と寸法を照合 ／ `WardMode.cpp`・`TestInterior.cpp` |
| 115 | 床と壁の接合 | SOURCE | 外周2本と病室側12本の巾木を配置。高さ8cm・10cm、床と壁への接触を検査 ／ `WardMode.cpp`・`Bays.inl`・`TestInterior.cpp` |
| 116 | 家具配置 | SOURCE | 24輪の床からの浮き、点滴台、床頭台の本とコップの重なりを修正。配置を数値検査 ／ `Bays.inl`・`WardMode.cpp`・`TestInterior.cpp` |
| 117 | 壁面の傷や汚れ | SOURCE | オリジナルの壁面汚れ・擦り傷を生成（UE未検証） ／ `WearTexture.py`・`Atmosphere.py` |
| 118 | 時計 | SOURCE | 直径42cmの文字盤、半径17cmに30度間隔の12目盛、針2本の寸法と位置を検査 ／ `WardMode.cpp`・`TestInterior.cpp` |
| 119 | 生活感 | SOURCE | 各病室のリネン・掲示小物を追加 ／ `WardMode.cpp` |
| 120 | 建築スケール | SOURCE | 6室の間仕切り・床・天井・家具をcm単位の共通定数で配置。生成式の数値試験済み ／ `WardInterior.h`・`TestInterior.py` |

## 廊下・施設

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 121 | 廊下幅 | SOURCE | 6室の見た目の開口幅を通行判定の220cmに統一。廊下・対戦用の衝突仕様は維持 ／ `Bays.inl`・`TestInterior.py` |
| 122 | 廊下奥行き | SOURCE | 出入口で区切った廊下案内帯を両側に追加し、左右の連続性を検査。遠近感は実画面待ち ／ `WardInterior.h`・`TestInterior.cpp` |
| 123 | ナースステーション | SOURCE | ナースステーション周辺の時計・案内 ／ `WardMode.cpp` |
| 124 | 受付 | SOURCE | 受付の腰壁、記入台、呼鈴を追加。位置と既存カウンターの寸法を確認 ／ `WardMode.cpp`・`TestInterior.cpp` |
| 125 | 診察室 | SOURCE | 診察室の机・椅子・診察台等の独立プレビュー。本編マップ・移動判定未追加（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 126 | 談話室 | SOURCE | 既存の待合に閲覧棚と肘掛けを追加。独立した談話室の増築なし ／ `WardMode.cpp`・`TestInterior.cpp` |
| 127 | 食堂 | SOURCE | 食堂のテーブル・椅子・配膳台の独立プレビュー。本編マップ未追加（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 128 | トイレ | SOURCE | トイレの便器・目隠し壁の独立プレビュー。専用素材と本編組込み待ち（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 129 | 洗面台 | SOURCE | 洗面台・蛇口・鏡の独立プレビュー。水・反射の実材質は未追加（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 130 | 階段 | SOURCE | 12段の階段・手すりの独立プレビュー。移動・衝突判定未追加（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 131 | 手すり | SOURCE | 手すりの支持部を腰壁へ接続し、浮きと間隔を検査 ／ `Bays.inl`・`TestInterior.cpp` |
| 132 | エレベーター | SOURCE | エレベーター扉・操作盤の独立プレビュー。乗降処理未追加（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 133 | 非常口表示 | SOURCE | EXIT表示を案内板の1.5cm手前に配置。向き180度と指定文字サイズ20を検査。実画面の可読性は未確認 ／ `WardMode.cpp`・`TestInterior.cpp` |
| 134 | 案内板 | SOURCE | 病室案内301〜306の文字列、案内板からの距離1.5cm、向きと指定サイズ15を検査。読める距離は未確認 ／ `WardMode.cpp`・`TestInterior.cpp` |
| 135 | 消火器 | SOURCE | 操作範囲外に壁付け消火器と表示を追加（実画面待ち） ／ `WardMode.cpp` |
| 136 | 医療ワゴン | SOURCE | 停車中のワゴンを通路外に追加。看護師操作のカート・突進は従来の仕様 ／ `WardMode.cpp`・`TestInterior.cpp` |
| 137 | 書類・クリップボード | SOURCE | 部分対応：壁面掲示用の書類風ディテール ／ `WardMode.cpp` |
| 138 | 配管・換気口 | SOURCE | 配管、吊り具、換気口を天井に追加・整列。高さと干渉を数値検査 ／ `WardMode.cpp`・`WardInterior.h`・`TestInterior.cpp` |
| 139 | 掲示板 | SOURCE | 病室6枚の掲示板、用紙と24本の行の接触と配置範囲を検査。掲示物の画質は未確認 ／ `Bays.inl`・`TestInterior.cpp` |
| 140 | 屋外外観 | SOURCE | 病棟外観・窓・通路・外灯の独立プレビュー。本編屋外マップ未追加（部分対応、UE未検証） ／ `FacilityQA.inl` |

## 照明

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 141 | Lumenまたは照明システム | SOURCE | 既存DX11を維持し照明プリセット追加（Lumen未適用） ／ `Options.inl`・`WardMode.cpp` |
| 142 | 間接光 | SOURCE | 環境QA専用で床からの反射光を2灯の補助光で近似。DX11維持、実際の間接光は未導入 ／ `VisualQA.inl`・`TestVisualQA.py` |
| 143 | 顔の影 | SOURCE | 顔の法線と照明処理の接続を確認。首の陰影の左右差を計算で照合。顔に落ちる影は実GPU待ち ／ `WardMode.cpp`・`TestRendering.py` |
| 144 | 首元の接触影 | SOURCE | 襟際の頂点色を6人×51方向で計算。左右対称と肩への減衰を確認。材質の法線入力も検査。接触影は未確認 ／ `WardMode.cpp`・`TestRendering.py` |
| 145 | 蛍光灯色温度 | SOURCE | 部分対応：照明プリセットの色補間 ／ `Options.inl`・`WardMode.cpp` |
| 146 | 病室照明 | SOURCE | 4照明モードの倍率と色を実計算式で確認。品質・演出・雨を含む96通りを模擬機器で検査 ／ `Options.inl`・`WardMode.cpp`・`TestRendering.py` |
| 147 | 廊下暗部 | SOURCE | 部分対応：暗部の調整候補となる明るいプリセット ／ `Options.inl`・`WardMode.cpp` |
| 148 | 自然光方向 | SOURCE | 明るい照明設定で窓方向からのみスポット照明（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 149 | 昼間照明 | SOURCE | 部分対応：明るい照明プリセット（太陽光ではない） ／ `Options.inl`・`WardMode.cpp` |
| 150 | 夜間照明 | SOURCE | 夜間照明を初期選択に設定。基準強度1倍と昼用光源の非表示を検査。暗部の視認性は保留 ／ `Options.inl`・`WardMode.cpp`・`TestRendering.py` |
| 151 | 非常灯 | SOURCE | 非常灯の強度倍率0.55と暖色への補間を数値照合。実際の明暗や演出は撮影待ち ／ `WardMode.cpp`・`TestRendering.py` |
| 152 | 懐中電灯の範囲 | SOURCE | 肩越し視点の任意懐中電灯（距離950cm、コーン設定）（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 153 | 懐中電灯の影 | SOURCE | 懐中電灯の影は中・高品質で有効。ベンチマークの品質確定後に照明に適用 ／ `Options.inl`・`WardMode.cpp` |
| 154 | 金属反射 | SOURCE | 金属部品の粗さを0.19から0.31に変更。反射の白飛びは照明別の撮影待ち ／ `WardMode.cpp`・`VisualQA.py` |
| 155 | 床反射 | SOURCE | 床タイル2色を粗さ0.39/0.43に設定。床を2グループに維持、反射の強さは未判定 ／ `WardMode.cpp`・`TestInterior.py` |
| 156 | ガラス反射 | SOURCE | 部分対応：Fresnel角度依存のガラス風反射・光沢。実反射は未検証（UE未検証） ／ `Atmosphere.py`・`WardMode.cpp` |
| 157 | 白飛び | SOURCE | 人物・環境画像の輝度251以上の割合と99パーセンタイルを記録。境界値の模擬検査済み ／ `VisualQA.py`・`TestVisualQA.py` |
| 158 | 黒つぶれ | SOURCE | 輝度4以下の割合と1パーセンタイルを記録。低照度演出による黒は自動不合格にしない ／ `VisualQA.py`・`TestVisualQA.py` |
| 159 | 自動露出 | SOURCE | 通常は露出固定を維持。環境QAのみヒストグラム露出の範囲を±0.3に制限して比較。実測待ち ／ `VisualQA.inl`・`RenderingAudit.py`・`TestVisualQA.py` |
| 160 | 照明による肌色変化 | SOURCE | 7照明・演出モードの顔を固定カメラで取得するQA（UE未検証） ／ `VisualQA.inl`・`VisualQA.py` |

## 演出

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 161 | 局所霧 | SOURCE | 部分対応：任意の低密度の高さ霧。局所霧ではない（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 162 | 埃 | SOURCE | 32個のインスタンス化した埃、映画風のみ（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 163 | 蛍光灯の明滅 | SOURCE | 部分対応：1光源の3%以内の緩やかな変動。急な点滅なし（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 164 | 遠方の影 | SOURCE | 低品質のみ小型背景装飾の影を無効化。遠景全体の影は未評価（部分対応、UE未検証） ／ `WardMode.cpp` |
| 165 | 窓の雨粒 | SOURCE | 任意窓雨粒をインスタンス化、既定オフ（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 166 | 雨粒の流れ | SOURCE | 雨粒の落下・再配置を10Hz更新（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 167 | 窓の曇り | SOURCE | 窓レイヤーのHazeを雨設定で変更（UE未検証） ／ `Atmosphere.py`・`WardMode.cpp` |
| 168 | 夜間外景 | SOURCE | 昼夜独立外景・窓の発光と夜間外灯の検証モード。実画面撮影待ち（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 169 | 停電 | SOURCE | 部分対応：消灯風低照度プリセット。ゲームイベントではない（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 170 | 非常灯切り替え | SOURCE | 設定から非常灯プリセットに切り替え（停電演出ではない） ／ `Options.inl`・`WardMode.cpp` |
| 171 | 色調補正 | SOURCE | 任意の軽い彩度補正、軽減時はなし（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 172 | 被写界深度 | SOURCE | 診察室の被写界深度オフ/オン比較（プレビュー専用）。実画面待ち（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 173 | ブルーム | SOURCE | 演出軽減でブルーム強度を0.26から0.08へ下げる設定と上書きの有効化を検査 ／ `Options.inl`・`WardMode.cpp`・`TestRendering.py` |
| 174 | モーションブラー | SOURCE | カメラ側のモーションブラー量も0に設定。プロジェクト既定オフを静的検査 ／ `WardMode.cpp`・`DefaultEngine.ini`・`TestRendering.py` |
| 175 | 画面ノイズ | SOURCE | 任意の低強度フィルムグレイン、軽減時なし（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 176 | ビネット | SOURCE | 演出軽減でビネット強度を0.27から0.10へ下げる設定と上書きの有効化を検査 ／ `Options.inl`・`WardMode.cpp`・`TestRendering.py` |
| 177 | カメラ揺れ | SOURCE | 演出軽減時はカメラの揺れをゼロにする。設定別の計算を検査、実機での操作感は未確認 ／ `WardMode.cpp`・`TestRendering.py` |
| 178 | カメラ壁貫通 | SOURCE | 32分割のサンプル判定を壁・窓・扉との線分交差に変更。角、開口、30/60/120Hzでの復帰を数値検査 ／ `WardCamera.h`・`TestCamera.cpp` |
| 179 | 場面転換 | SOURCE | 役選択/対戦移行の0.22秒非点滅フェード（UE未検証） ／ `WardMode.cpp` |
| 180 | 点滅軽減・演出強度 | SOURCE | 演出軽減時に雨・埃・粒状感と光量の変動を停止。画面フラッシュ抑制の条件を検査。実画面待ち ／ `Options.inl`・`WardMode.cpp`・`TestRendering.py` |

## 品質・最適化

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 181 | キャラクターポリゴン | SOURCE | 通常と軽量の胴体を数値比較し、三角形を制服別31.8〜41.4%削減。頭部のポリゴンは維持。実Head.binは未取得 ／ `WardTorsoLOD.h`・`TestTorsoLOD.cpp`・`MeshAudit.py` |
| 182 | Nanite適用可否 | SOURCE | 現状のDX11/SM5ではNaniteを見送り。対象APIの追加・配列の上書きを検出して再評価を促す判定とメッシュ生成箇所の集計を追加。実GPU未確認 ／ `RenderingAudit.py`・`TestRendering.py` |
| 183 | テクスチャ解像度 | SOURCE | 原画9枚の寸法とUE取込履歴を検査。記録後の原画だけの変更を模擬試験で検出。履歴と照合情報がない既存素材は未確認 ／ `Surfaces.py`・`TestMaterials.py`・`RenderingAudit.py` |
| 184 | テクスチャストリーミング | SOURCE | 取込時と再利用時にnever_streamと圧縮設定を記録し模擬UEで検査。取得不可はnull。実際のuassetとGPU使用量は未測定 ／ `Surfaces.py`・`TestMaterials.py` |
| 185 | キャラクターLOD | SOURCE | 低画質で試合開始時のNPCに胴体の軽量版を用意。14.5m以上で切替、12.5m以下で復帰。境界・欠損・三角形を検査。UE性能は未測定 ／ `WardFaceLOD.h`・`WardTorsoLOD.h`・`WardMode.cpp`・`TestTorsoLOD.cpp` |
| 186 | 背景LOD | SOURCE | 低品質のみ24cm以下の静的装飾に23.5mの距離カリング。壁・人物・カーテンは対象外（部分対応、UE未検証） ／ `WardMode.cpp` |
| 187 | マテリアル数 | SOURCE | 色と発光量を丸めず素材を共有。環境撮影でPart呼び出し・固有材質・再利用数を記録。模擬値で検査 ／ `WardMode.cpp`・`VisualQA.inl`・`TestVisualQA.py` |
| 188 | 描画コール | SOURCE | 床728個を2グループ化。複製した材質でインスタンス描画を有効化し、保存状態を検査。実測待ち ／ `WardMode.cpp`・`Atmosphere.py`・`TestMaterials.py` |
| 189 | シャドウ負荷 | SOURCE | 床の影を投影しない、受影は保持 ／ `WardMode.cpp` |
| 190 | パーティクル負荷 | SOURCE | 雨・埃をインスタンス化し10Hz更新、既定無描画。材質の使用フラグも検査。実測待ち ／ `WardMode.cpp`・`Atmosphere.py`・`TestMaterials.py` |
| 191 | GPUメモリ計測 | SOURCE | Windows WDDMプロセス別専用/共有GPUメモリの独立測定コード。未取得はnull、実機計測待ち（部分対応、UE未検証） ／ `MeasureResources.py`・`Benchmark.py` |
| 192 | CPU・GPU計測 | SOURCE | 部分対応：GPU/フレームタイム計測、別測定のCPU累積秒・プロセスメモリ採取コード（実機未実行） ／ `MeasureResources.py`・`Benchmark.py` |
| 193 | 品質設定 | SOURCE | 品質3段階と描画設定5系統を照合。低画質で始めた試合だけ遠距離NPCの胴体を軽量化。操作人物は元の密度 ／ `Options.inl`・`WardMode.cpp`・`TestRendering.py` |
| 194 | 低スペック検証 | SOURCE | 同じ低画質・髪設定で胴体の通常表示と軽量表示を比較。軽量化の記録がない組を除外する検査に合格。実測待ち ／ `Benchmark.py`・`TestBenchmark.py` |
| 195 | FPS検証 | SOURCE | 各240フレームで平均FPSと遅い1%を集計。欠損・重複・範囲外の人数・非有限値を模擬試験で拒否。実測待ち ／ `Benchmark.py`・`TestBenchmark.py` |
| 196 | 異なる解像度 | SOURCE | 指定した幅・高さとベンチマークの全フレームの寸法を照合。模擬データで不一致を拒否。実解像度での撮影待ち ／ `Benchmark.py`・`TestBenchmark.py` |
| 197 | メッシュ貫通総点検 | SOURCE | 実メッシュ首接合、四肢回帰、姿勢90画面の検査コード（UE未検証） ／ `QA.inl`・`VisualQA.inl` |
| 198 | 全マップ不具合 | SOURCE | 既存1ステージのゲーム画面検査を全20ファイルに拡張（実行待ち） ／ `Release.py`・`QA.inl` |
| 199 | 修正前後比較 | SOURCE | 10群865枚の比較を用意。通常と軽量の180組を同一ビルドで照合し、旧版685・613・343枚の不足群を記録。模擬検査のみ ／ `GraphicsBuildLoop.py`・`VisualQA.py`・`TestVisualQA.py` |
| 200 | 最終ビルド品質検証 | SOURCE | Shipping、実データ監査、ゲーム回帰20枚、通常343枚、試作216枚・引き戸54枚・投球72枚・軽量180枚、ZIP検査を実装。実ビルド待ち ／ `Release.py`・`TestRelease.py` |
