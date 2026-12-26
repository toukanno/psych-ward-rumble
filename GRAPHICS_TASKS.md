# グラフィック改善 200項目管理台帳

2026-12-26 / オフライン作業。DONE は実画面・UEテストを確認した場合のみとする。 集計: SOURCE=135, BASE=65, WAIT=0, OPEN=0, DONE=0。
- SOURCE: ソース変更または部分対応あり。未コンパイル・未実画面。
- BASE: 既存の処理・素材または関連箇所を調査。新しい修正や目的の機能を実装したという意味はない。
- WAIT: UE実行、素材、仕様確認が必要な残作業。
- OPEN: 今回は未改修。
- DONE: 実行検証済み（現時点で0件）。

### 検証範囲

- 全項目ともWindows版のコンパイル、実モデルでの撮影、画質判定は未実施。WAIT が0でも SOURCE に部分実装・計測のみ・検証専用の試作が含まれる。BASE に対する見た目の変更要否は実画像を見て決める。
- 下表のファイル名は Source/Ward、Tools、Config またはリポジトリ直下からの参照。QA用の専用画面に出る実装は通常プレイに反映されない。
- 元の制服3枚の拡張サンプル範囲で背景色候補33件から0件。白衣裾の不要な5断面を除いた同じ形状でUV補正の有無を比較。通常行342,480、補間行1,208,918、隣接行を含めた範囲1,559,636サンプルで各0件。範囲には重複がある。
- 顔6人の前後12区間と襟6区間は計3,234,775サンプルで背景色候補0件。数値はCPU側の投影範囲検査。GPUのミップマップ、陰影、動作中の外観は未判定。再現方法は GRAPHICS_RESUME.md を参照。

## 首元・頭部

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 001 | 頭部と首のメッシュの継ぎ目 | SOURCE | 共通アンカー50点と左右端の表裏を含む52サンプルで照合。位置差0.05cm以内を要求 ／ `WardSeam.h`・`VisualQA.inl`・`TestSeam.cpp` |
| 002 | 首の長さ | BASE | 既存の長さを維持。6人物×3制服で高さの一致を検査 ／ `WardSeam.h`・`TestSeam.cpp` |
| 003 | 首の太さ | BASE | 既存の幅28/32を維持し、頭と胴で定義を共有。太さの調整要否は目視待ち ／ `WardSeam.h`・`WardRig.inl` |
| 004 | 首と肩の接続 | SOURCE | 輪郭の実勾配に沿う法線（WardMode.cpp） ／ `WardMode.cpp`・`WardRig.inl` |
| 005 | 頭部と首の肌色 | SOURCE | 頭と胴で制服別の肌の帯と頂点色を共有。背面の黒い襟を避け、撮影時に頂点色の一致も確認 ／ `WardSeam.h`・`VisualQA.inl`・`TestSeam.cpp` |
| 006 | 首元のテクスチャ境界 | SOURCE | 左右端の表裏を隣接頂点から選択。3制服の全輪郭辺のUV一致をC++で検査。描画時許容差0.01画素 ／ `WardSeam.h`・`VisualQA.inl`・`TestSeam.cpp` |
| 007 | 首のボーン位置 | BASE | 既存MetaHuman DNAと頭部ジョイント ／ `WardRig.inl`・`FaceTrack.py` |
| 008 | 頭部回転時の変形 | SOURCE | 6人物×3制服×7動作×61フレーム×50点の逆回転の数値検査に合格。実Head.binでの確認待ち ／ `CheckNeck.py`・`VisualQA.inl` |
| 009 | 首元のメッシュ貫通 | SOURCE | 接合ギャップ0.05cm以下の検査、衣服全体は目視待ち（UE未検証） ／ `CheckNeck.py`・`VisualQA.inl` |
| 010 | 頭部と胴体の法線 | SOURCE | 輪郭で解析法線を共有。接合部52サンプルの法線内積0.995以上を要求 ／ `WardSeam.h`・`VisualQA.inl`・`TestSeam.cpp` |
| 011 | 鎖骨の形状 | SOURCE | 首接合リング外の鎖骨の微小な連続起伏（UE未検証） ／ `WardBodyData.h`・`TestPose.cpp` |
| 012 | 胸鎖乳突筋 | SOURCE | 首前側・側面の微小な筋肉起伏、接合点は固定（部分対応、UE未検証） ／ `WardBodyData.h`・`TestPose.cpp` |
| 013 | 喉周辺の形状 | SOURCE | 喉中央の微小な起伏、接合点は固定（部分対応、UE未検証） ／ `WardBodyData.h`・`TestPose.cpp` |
| 014 | 後頭部から背中への接続 | SOURCE | 胴体断面の法線改善 ／ `WardMode.cpp`・`WardRig.inl` |
| 015 | 顎下の影 | SOURCE | 頭部の面法線改善、影は実機確認 ／ `WardMode.cpp`・`WardRig.inl` |
| 016 | 襟と首の隙間 | SOURCE | 襟上の肌を制服別に指定。6区間の襟へのUV補間で背景色候補0。立体的な隙間は実画面待ち ／ `WardSeam.h`・`PortraitAudit.py` |
| 017 | 首のスキニングウェイト | SOURCE | 首の回転補償重みを独立化 ／ `WardMode.cpp`・`WardRig.inl` |
| 018 | 首を傾けた際の崩れ | SOURCE | 首回転時の補償 ／ `WardMode.cpp`・`WardRig.inl` |
| 019 | 首元のLOD | SOURCE | 首リングの幾何を変えない遠距離NPCの時間LOD、近接/QAは従来30Hz。ポリゴンLODと実測は未対応（部分対応、UE未検証） ／ `WardFaceLOD.h`・`WardMode.cpp` |
| 020 | 全キャラクター360度確認 | SOURCE | 6人×3制服×10視点で検査するコード。連続回転中の全角度は未評価 ／ `WardSeam.h`・`VisualQA.inl`・`TestSeam.cpp` |

## 顔・表情

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 021 | 顔の左右バランス | BASE | 既存人物形状 ／ `WardMode.cpp`・`WardRig.inl` |
| 022 | 目の位置 | BASE | 既存眼球位置 ／ `WardMode.cpp`・`WardRig.inl` |
| 023 | 眼球の大きさ | BASE | 既存眼球形状 ／ `WardMode.cpp`・`WardRig.inl` |
| 024 | 瞳の質感 | BASE | 虹彩/白目テクスチャ ／ `Portrait.py`・`Surfaces.py` |
| 025 | まぶたの形状 | BASE | 既存顔メッシュ ／ `WardMode.cpp`・`WardRig.inl` |
| 026 | 瞬き | BASE | 既存の決定論的な瞬き。遠方更新間隔変更は別途検証 ／ `WardMode.cpp`・`WardRig.inl` |
| 027 | 鼻の立体感 | BASE | 既存顔メッシュ ／ `WardMode.cpp`・`WardRig.inl` |
| 028 | 唇の厚さ | BASE | 既存顔メッシュ ／ `WardMode.cpp`・`WardRig.inl` |
| 029 | 口内モデル | SOURCE | QA限定。変形に追従する口内と舌のメッシュを試作。実際の開閉時の露出と貫通は未確認 ／ `WardFaceDetails.inl`・`TestFaceDetails.cpp` |
| 030 | 歯の質感 | SOURCE | QA限定。前歯6本とエナメル質の色・粗さを試作。歯列全体や透過表現は未実装 ／ `WardFaceDetails.inl`・`TestFaceDetails.cpp` |
| 031 | 耳の形状 | BASE | 既存顔メッシュ ／ `WardMode.cpp`・`WardRig.inl` |
| 032 | 眉毛の密度 | SOURCE | QA限定。顔への追従点から人物別の眉毛束を生成。実画像との二重眉・浮きの確認待ち ／ `WardFaceDetails.inl`・`TestFaceDetails.cpp` |
| 033 | 肌の毛穴 | BASE | 既存肌マイクロノーマル ／ `Portrait.py`・`Surfaces.py` |
| 034 | 肌のラフネス | SOURCE | 頭と襟の粗さを補間。逆光と斜め視点での照り返しは実機待ち ／ `Portrait.py`・`Surfaces.py` |
| 035 | 皮膚の半透明表現 | SOURCE | 首素材を複製するSSS比較用ジェネレーター。通常プレイ無効。実材質生成・色比較待ち ／ `SkinPreview.py` |
| 036 | 表情変化時の崩れ | SOURCE | 接合部の固定化、顔面法線の統合 ／ `WardMode.cpp`・`WardRig.inl` |
| 037 | 疲労時の表情 | SOURCE | HPと経過時間による眉・目・呼吸の疲労表情（UE未検証） ／ `WardMode.cpp`・`WardRig.inl` |
| 038 | 緊張時の表情 | BASE | 既存被弾表情 ／ `WardMode.cpp`・`WardRig.inl` |
| 039 | リップシンク | BASE | 既存FaceTrack/RigLogic（話者音声同期は別） ／ `WardRig.inl`・`FaceTrack.py` |
| 040 | 無表情時の自然さ | BASE | 既存待機表情 ／ `WardMode.cpp`・`WardRig.inl` |

## 体格・人体

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 041 | 頭身 | BASE | 既存頭身の異なる人物 ／ `WardMode.cpp` |
| 042 | 肩幅 | SOURCE | 6人物別の肩幅、関節位置と胴の連動。首リング不変（UE未検証） ／ `WardBodyData.h`・`TestPose.cpp` |
| 043 | 胸部 | SOURCE | 6人物別の胸部の奥行きと幅（UE未検証） ／ `WardBodyData.h`・`TestPose.cpp` |
| 044 | 背中 | SOURCE | 背中の断面法線 ／ `WardMode.cpp` |
| 045 | 腰の位置 | BASE | 既存腰関節 ／ `WardMode.cpp` |
| 046 | 腕の長さ | BASE | 既存腕関節 ／ `WardMode.cpp` |
| 047 | 上腕の太さ | BASE | 既存断面形状 ／ `Profiles.inl`・`WardMode.cpp` |
| 048 | 肘の形状 | SOURCE | 肘の断面法線と曲げ更新 ／ `Profiles.inl`・`WardMode.cpp` |
| 049 | 手首の接続 | SOURCE | 手首の断面奥行きを580–640行で連続補間、C++数値試験済み。実メッシュ目視待ち（部分対応、UE未検証） ／ `WardBodyData.h`・`TestPose.cpp` |
| 050 | 手の大きさ | SOURCE | 6人物別の手幅補間。独立した指付きの手はプレビュー専用で、ゲーム本編へのフィットは未実施 ／ `WardBodyData.h`・`TestPose.cpp` |
| 051 | 指の長さ | SOURCE | 6体型の独立手モデル試作、指の長さをC++数値検証。既存の手へのフィット未実施（部分対応、UE未検証） ／ `WardHandData.h`・`HandQA.inl` |
| 052 | 指関節 | SOURCE | 指ごとの2/3関節、開き・緩み・握りの試作と長さ保存検証。本編スキンウェイト未適用（部分対応、UE未検証） ／ `WardHandData.h`・`HandQA.inl` |
| 053 | 爪 | SOURCE | 遠位関節に追従する爪の独立形状試作、36枚の手QA。実際のゲーム用手モデルへの統合待ち（部分対応、UE未検証） ／ `WardHandData.h`・`HandQA.inl` |
| 054 | 脚の長さ | BASE | 既存脚関節 ／ `Profiles.inl`・`WardMode.cpp` |
| 055 | 膝の形状 | SOURCE | 連続スキニングの膝、重複キャップを除去 ／ `Profiles.inl`・`WardMode.cpp` |
| 056 | 足首 | SOURCE | 靴と足首の形状を滑らかに補間（部分対応、UE未検証） ／ `Profiles.inl`・`WardMode.cpp` |
| 057 | 足の大きさ | BASE | 既存靴形状 ／ `Profiles.inl`・`WardMode.cpp` |
| 058 | 年齢別の体格 | BASE | 既存6名の年齢別外形 ／ `WardMode.cpp` |
| 059 | 人物別シルエット | BASE | 既存6名 ／ `WardMode.cpp` |
| 060 | 全身プロポーション検証 | SOURCE | 待機・歩行・走行の全身撮影を用意。6人物×3制服の体格差は実画面待ち ／ `WardMode.cpp`・`VisualQA.inl` |

## 衣服・髪

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 061 | 患者衣の生地 | BASE | 既存写真風患者衣 ／ `Profiles.inl`・`WardMode.cpp` |
| 062 | 患者衣の襟元 | SOURCE | 患者衣の首境界を正面196行・背面180行の肌に合わせ、頂点色・粗さを共有 ／ `WardSeam.h`・`PortraitAudit.py` |
| 063 | 衣服と皮膚の貫通 | SOURCE | 首の固定化と膝の重複面除去（全衣服は未検証） ／ `WardMode.cpp` |
| 064 | 袖口 | SOURCE | 袖断面の法線を補正。制服の表裏の端で背景を拾う範囲も縮小 ／ `WardScan.h`・`Profiles.inl`・`ScanAudit.py` |
| 065 | 衣服のシワ | BASE | 既存写真テクスチャ ／ `Profiles.inl`・`WardMode.cpp` |
| 066 | 縫い目 | BASE | 既存写真テクスチャ ／ `Profiles.inl`・`WardMode.cpp` |
| 067 | ボタン | BASE | 既存写真ボタン ／ `Profiles.inl`・`WardMode.cpp` |
| 068 | 衣服の使用感 | SOURCE | 襟・肌を避けた胴体布の微細な色ムラ（部分対応）（UE未検証） ／ `WardMode.cpp` |
| 069 | 衣服物理 | SOURCE | QA限定。歩行・被弾に応じた袖とズボンの減衰振動。半袖では前腕固定。布同士の衝突計算なし ／ `WardSecondary.inl`・`TestSecondary.cpp` |
| 070 | 看護師制服 | SOURCE | 看護師の名札、袖・膝の変形、腕のUV端を補正。短い袖の動きはQA限定 ／ `WardScan.h`・`Profiles.inl`・`ScanAudit.py` |
| 071 | 医師白衣 | SOURCE | 白衣の裾で両脚間の背景に落ちる5断面を除去。首の背面は襟を避け176行を参照。裾の形状は実画面待ち ／ `WardScan.h`・`Profiles.inl`・`ScanAudit.py` |
| 072 | 職員名札 | SOURCE | 職員バッジを追加 ／ `WardMode.cpp` |
| 073 | 靴の質感 | BASE | 既存靴テクスチャ ／ `Profiles.inl`・`WardMode.cpp` |
| 074 | 靴底 | BASE | 既存断面形状 ／ `Profiles.inl`・`WardMode.cpp` |
| 075 | 靴下 | SOURCE | QA限定。足首の3断面から制服別に靴下の縁を生成。膝に追従。足全体の靴下は未実装 ／ `WardMode.cpp`・`TestSeam.cpp` |
| 076 | 髪の生え際 | BASE | 既存Groom。顔上端のUV参照は改善したが毛根の位置は未変更 ／ `WardHair.inl` |
| 077 | 髪と頭皮の隙間 | BASE | 既存Groom ／ `WardHair.inl` |
| 078 | 髪の揺れ | SOURCE | QA限定。根元を固定した補助毛束の毛先を減衰振動させる。Groom本体のシミュレーションは未実装 ／ `WardSecondary.inl`・`TestSecondary.cpp` |
| 079 | 髪の光沢 | BASE | 既存毛髪マテリアル ／ `WardHair.inl` |
| 080 | 髪型追加 | BASE | 既存6種類の髪型 ／ `WardHair.inl` |

## アニメーション

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 081 | 待機動作 | BASE | 既存待機モーション ／ `Locomotion.inl`・`WardMode.cpp` |
| 082 | 呼吸動作 | BASE | 既存呼吸による表情 ／ `WardMode.cpp` |
| 083 | 歩行 | SOURCE | 歩行位相を正規化 ／ `Locomotion.inl`・`WardMode.cpp` |
| 084 | 走行 | SOURCE | 走行位相を正規化 ／ `Locomotion.inl`・`WardMode.cpp` |
| 085 | 方向転換 | BASE | 既存回転 ／ `Locomotion.inl`・`WardMode.cpp` |
| 086 | 歩行の足滑り | SOURCE | 体格スケールに合う接地高さ・位相補間（IKはなし） ／ `Locomotion.inl`・`WardMode.cpp` |
| 087 | 床への接地 | SOURCE | 脚の実寸で接地高さを補正。足首の前後を確認する追加撮影。床接触は実機待ち ／ `WardMode.cpp`・`VisualQA.inl` |
| 088 | 腕振り | SOURCE | 曲げ面の連続性と同一姿勢の再計算省略 ／ `Locomotion.inl`・`WardMode.cpp` |
| 089 | 首振り | SOURCE | 首の固定化・補間 ／ `WardMode.cpp`・`WardRig.inl` |
| 090 | 視線追従 | SOURCE | 実ターゲットへの眼球視線 ／ `WardMode.cpp`・`WardRig.inl` |
| 091 | 頭部回転範囲 | BASE | 既存限定回転 ／ `WardMode.cpp`・`WardRig.inl` |
| 092 | 着席 | SOURCE | オリジナル補間キー3点の着席姿勢（QAプレビューのみ）（UE未検証） ／ `WardPoseData.h`・`VisualQA.inl` |
| 093 | 立ち上がり | SOURCE | オリジナル補間キー3点の立ち上がり姿勢（QAプレビューのみ）（UE未検証） ／ `WardPoseData.h`・`VisualQA.inl` |
| 094 | ベッドに横になる | SOURCE | オリジナル横臥姿勢（QAプレビュー用ベッド）（UE未検証） ／ `WardPoseData.h`・`VisualQA.inl` |
| 095 | 寝返り | SOURCE | オリジナル寝返り姿勢（QAプレビューのみ）（UE未検証） ／ `WardPoseData.h`・`VisualQA.inl` |
| 096 | ドアを開ける | BASE | 既存Fノック機能（ドア開閉動作ではない） ／ `Bays.inl`・`WardMode.cpp` |
| 097 | 物を拾う | SOURCE | オリジナル拾う動作（QAプレビュー用小物）（UE未検証） ／ `WardPoseData.h`・`VisualQA.inl` |
| 098 | 驚く | BASE | 既存被弾モーション ／ `Locomotion.inl`・`WardMode.cpp` |
| 099 | モーション間の遷移 | SOURCE | 速度による歩行・走行の連続混合 ／ `Locomotion.inl`・`WardMode.cpp` |
| 100 | 複数アニメーションの破綻 | SOURCE | 膝と肘を独立して変形、回帰テストを追加 ／ `Locomotion.inl`・`WardMode.cpp` |

## 病室・病棟

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 101 | 壁材 | BASE | 既存床壁の材質 ／ `WardMode.cpp` |
| 102 | 壁紙の経年劣化 | SOURCE | オリジナル壁面摩耗のRGBA生成（UE未検証） ／ `WearTexture.py`・`Atmosphere.py` |
| 103 | 床材 | BASE | 既存の床材。描画負荷改善は188、材質品質は要確認 ／ `WardMode.cpp` |
| 104 | 天井ディテール | BASE | 既存天井格子・換気口 ／ `WardMode.cpp` |
| 105 | 病室ドア | SOURCE | 開いた状態のスライド扉パネル（UE未検証） ／ `WardMode.cpp` |
| 106 | ドアノブ | SOURCE | 通路外にスライド扉の取っ手を追加（UE未検証） ／ `WardMode.cpp` |
| 107 | 病室番号 | SOURCE | 301〜306の物理番号表示 ／ `WardMode.cpp` |
| 108 | ベッド | SOURCE | ベッドの縁ディテール追加 ／ `WardMode.cpp` |
| 109 | マットレス | BASE | 既存ベッドのマットレス ／ `WardMode.cpp` |
| 110 | シーツのシワ | SOURCE | 部分対応：リネンの縫い目（シワ造形は未対応） ／ `WardMode.cpp` |
| 111 | 枕 | SOURCE | 枕端の丸み ／ `WardMode.cpp` |
| 112 | カーテン透過 | SOURCE | 部分対応：プライバシーを維持した布の逆光風マテリアル。透過させない（UE未検証） ／ `Atmosphere.py`・`WardMode.cpp` |
| 113 | 窓ガラス | SOURCE | 部分対応：既存窓画像を維持し半透明光沢レイヤー（UE未検証） ／ `Atmosphere.py`・`WardMode.cpp` |
| 114 | 窓枠 | SOURCE | 窓の縦・横フレーム ／ `WardMode.cpp` |
| 115 | 床と壁の接合 | SOURCE | 壁の巾木 ／ `WardMode.cpp` |
| 116 | 家具配置 | BASE | 既存配置 ／ `WardMode.cpp` |
| 117 | 壁面の傷や汚れ | SOURCE | オリジナルの壁面汚れ・擦り傷を生成（UE未検証） ／ `WearTexture.py`・`Atmosphere.py` |
| 118 | 時計 | SOURCE | 病棟のアナログ時計 ／ `WardMode.cpp` |
| 119 | 生活感 | SOURCE | 各病室のリネン・掲示小物を追加 ／ `WardMode.cpp` |
| 120 | 建築スケール | BASE | 既存cm単位 ／ `Bays.inl`・`WardMode.cpp` |

## 廊下・施設

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 121 | 廊下幅 | BASE | 既存幅・衝突仕様 ／ `Bays.inl`・`WardMode.cpp` |
| 122 | 廊下奥行き | BASE | 既存肩越し視点 ／ `Bays.inl`・`WardMode.cpp` |
| 123 | ナースステーション | SOURCE | ナースステーション周辺の時計・案内 ／ `WardMode.cpp` |
| 124 | 受付 | BASE | 既存病棟受付風パネル ／ `WardMode.cpp` |
| 125 | 診察室 | SOURCE | 診察室の机・椅子・診察台等の独立プレビュー。本編マップ・移動判定未追加（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 126 | 談話室 | BASE | 既存待合椅子 ／ `WardMode.cpp` |
| 127 | 食堂 | SOURCE | 食堂のテーブル・椅子・配膳台の独立プレビュー。本編マップ未追加（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 128 | トイレ | SOURCE | トイレの便器・目隠し壁の独立プレビュー。専用素材と本編組込み待ち（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 129 | 洗面台 | SOURCE | 洗面台・蛇口・鏡の独立プレビュー。水・反射の実材質は未追加（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 130 | 階段 | SOURCE | 12段の階段・手すりの独立プレビュー。移動・衝突判定未追加（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 131 | 手すり | BASE | 既存壁の手すり ／ `WardMode.cpp` |
| 132 | エレベーター | SOURCE | エレベーター扉・操作盤の独立プレビュー。乗降処理未追加（部分対応、UE未検証） ／ `FacilityQA.inl` |
| 133 | 非常口表示 | SOURCE | EXITサイン ／ `WardMode.cpp` |
| 134 | 案内板 | SOURCE | 病室案内 ／ `WardMode.cpp` |
| 135 | 消火器 | SOURCE | 操作範囲外に壁付け消火器と表示を追加（実画面待ち） ／ `WardMode.cpp` |
| 136 | 医療ワゴン | BASE | 既存看護師カート ／ `WardMode.cpp` |
| 137 | 書類・クリップボード | SOURCE | 部分対応：壁面掲示用の書類風ディテール ／ `WardMode.cpp` |
| 138 | 配管・換気口 | BASE | 既存換気口 ／ `WardMode.cpp` |
| 139 | 掲示板 | SOURCE | 病室掲示パネル ／ `WardMode.cpp` |
| 140 | 屋外外観 | SOURCE | 病棟外観・窓・通路・外灯の独立プレビュー。本編屋外マップ未追加（部分対応、UE未検証） ／ `FacilityQA.inl` |

## 照明

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 141 | Lumenまたは照明システム | SOURCE | 既存DX11を維持し照明プリセット追加（Lumen未適用） ／ `Options.inl`・`WardMode.cpp` |
| 142 | 間接光 | BASE | 既存点光源、Lumenなし ／ `WardMode.cpp` |
| 143 | 顔の影 | SOURCE | 顔の法線と照明プリセット ／ `WardMode.cpp` |
| 144 | 首元の接触影 | SOURCE | 首のマテリアル・法線 ／ `WardMode.cpp` |
| 145 | 蛍光灯色温度 | SOURCE | 部分対応：照明プリセットの色補間 ／ `Options.inl`・`WardMode.cpp` |
| 146 | 病室照明 | SOURCE | 照明の強度プリセット ／ `Options.inl`・`WardMode.cpp` |
| 147 | 廊下暗部 | SOURCE | 部分対応：暗部の調整候補となる明るいプリセット ／ `Options.inl`・`WardMode.cpp` |
| 148 | 自然光方向 | SOURCE | 明るい照明設定で窓方向からのみスポット照明（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 149 | 昼間照明 | SOURCE | 部分対応：明るい照明プリセット（太陽光ではない） ／ `Options.inl`・`WardMode.cpp` |
| 150 | 夜間照明 | SOURCE | 既存夜間照明を選択可能 ／ `Options.inl`・`WardMode.cpp` |
| 151 | 非常灯 | SOURCE | 点滅なしの非常灯色プリセット ／ `Options.inl`・`WardMode.cpp` |
| 152 | 懐中電灯の範囲 | SOURCE | 肩越し視点の任意懐中電灯（距離950cm、コーン設定）（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 153 | 懐中電灯の影 | SOURCE | 懐中電灯の影は中・高品質で有効。ベンチマークの品質確定後に照明に適用 ／ `Options.inl`・`WardMode.cpp` |
| 154 | 金属反射 | BASE | 既存金属反射、設定変更なし。実画面評価が必要 ／ `WardMode.cpp` |
| 155 | 床反射 | BASE | 既存床粗さ設定 ／ `WardMode.cpp` |
| 156 | ガラス反射 | SOURCE | 部分対応：Fresnel角度依存のガラス風反射・光沢。実反射は未検証（UE未検証） ／ `Atmosphere.py`・`WardMode.cpp` |
| 157 | 白飛び | BASE | 既存露出固定 ／ `Options.inl`・`WardMode.cpp` |
| 158 | 黒つぶれ | BASE | 既存複数点光源 ／ `WardMode.cpp` |
| 159 | 自動露出 | BASE | 既存固定露出、安易に自動化しない ／ `Options.inl`・`WardMode.cpp` |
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
| 173 | ブルーム | SOURCE | ブルーム強度低減 ／ `Options.inl`・`WardMode.cpp` |
| 174 | モーションブラー | BASE | 既存モーションブラーOFF ／ `Options.inl`・`WardMode.cpp` |
| 175 | 画面ノイズ | SOURCE | 任意の低強度フィルムグレイン、軽減時なし（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 176 | ビネット | SOURCE | ビネット強度低減 ／ `Options.inl`・`WardMode.cpp` |
| 177 | カメラ揺れ | SOURCE | 演出軽減で揺れを抑止 ／ `Options.inl`・`WardMode.cpp` |
| 178 | カメラ壁貫通 | BASE | 既存壁判定による肩越しカメラ短縮 ／ `WardMode.cpp` |
| 179 | 場面転換 | SOURCE | 役選択/対戦移行の0.22秒非点滅フェード（UE未検証） ／ `WardMode.cpp` |
| 180 | 点滅軽減・演出強度 | SOURCE | 演出軽減設定 ／ `Options.inl`・`WardMode.cpp` |

## 品質・最適化

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 181 | キャラクターポリゴン | SOURCE | Head.binの描画対象の肌・眼球別に三角形を集計。退化・非多様体・首50点を検査。生成物待ち、削減未実施 ／ `MeshAudit.py`・`CheckNeck.py` |
| 182 | Nanite適用可否 | BASE | 既存DX11/SM5のためNanite導入は別環境検討 ／ `DefaultEngine.ini` |
| 183 | テクスチャ解像度 | BASE | 原本9枚の実寸・容量上限の静的調査を実施。画質比較なしに縮小しない ／ `GRAPHICS_PERFORMANCE.md` |
| 184 | テクスチャストリーミング | BASE | 既存ストリーミング無効設定、実機で容量確認が必要 ／ `DefaultEngine.ini` |
| 185 | キャラクターLOD | SOURCE | 距離に応じた表情更新（低品質時30/15/10Hz）をベンチでも適用。幾何LODは未対応 ／ `WardFaceLOD.h`・`WardMode.cpp` |
| 186 | 背景LOD | SOURCE | 低品質のみ24cm以下の静的装飾に23.5mの距離カリング。壁・人物・カーテンは対象外（部分対応、UE未検証） ／ `WardMode.cpp` |
| 187 | マテリアル数 | BASE | 既存色別マテリアル。188は描画コンポーネント数の改善 ／ `WardMode.cpp` |
| 188 | 描画コール | SOURCE | 床728個を2グループ化。複製した材質でインスタンス描画を有効化し、保存状態を検査。実測待ち ／ `WardMode.cpp`・`Atmosphere.py`・`TestMaterials.py` |
| 189 | シャドウ負荷 | SOURCE | 床の影を投影しない、受影は保持 ／ `WardMode.cpp` |
| 190 | パーティクル負荷 | SOURCE | 雨・埃をインスタンス化し10Hz更新、既定無描画。材質の使用フラグも検査。実測待ち ／ `WardMode.cpp`・`Atmosphere.py`・`TestMaterials.py` |
| 191 | GPUメモリ計測 | SOURCE | Windows WDDMプロセス別専用/共有GPUメモリの独立測定コード。未取得はnull、実機計測待ち（部分対応、UE未検証） ／ `MeasureResources.py`・`Benchmark.py` |
| 192 | CPU・GPU計測 | SOURCE | 部分対応：GPU/フレームタイム計測、別測定のCPU累積秒・プロセスメモリ採取コード（実機未実行） ／ `MeasureResources.py`・`Benchmark.py` |
| 193 | 品質設定 | SOURCE | 品質設定3段階 ／ `Options.inl`・`WardMode.cpp` |
| 194 | 低スペック検証 | SOURCE | 部分対応：低・中・高品質と解像度別ベンチマーク。実機未実行（UE未検証） ／ `Benchmark.py`・`TestGraphics.py` |
| 195 | FPS検証 | SOURCE | FPS集計・不正値検出 ／ `Benchmark.py`・`TestGraphics.py` |
| 196 | 異なる解像度 | SOURCE | 複数解像度ベンチマーク ／ `Benchmark.py`・`TestGraphics.py` |
| 197 | メッシュ貫通総点検 | SOURCE | 実メッシュ首接合、四肢回帰、姿勢90画面の検査コード（UE未検証） ／ `QA.inl`・`VisualQA.inl` |
| 198 | 全マップ不具合 | SOURCE | 既存1ステージのゲーム画面検査を全20ファイルに拡張（実行待ち） ／ `Release.py`・`QA.inl` |
| 199 | 修正前後比較 | SOURCE | 変更前後で5群343枚を同じ構図で比較。追加試作は同一ビルド内で108組を別比較。未撮影 ／ `GraphicsBuildLoop.py`・`VisualQA.py` |
| 200 | 最終ビルド品質検証 | SOURCE | Shippingビルド、343枚と通常20枚の回帰、任意で試作216枚、ZIP検査を自動実行するコード。実行未確認 ／ `Release.py`・`TestRelease.py` |
