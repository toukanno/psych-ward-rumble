# グラフィック改善 200項目管理台帳

2026-12-26 / UE 5.9 統合版。実機確認前の台帳です。実行結果と証拠を確認した行だけ DONE に更新します。

集計：SOURCE=200, BASE=0, WAIT=0, OPEN=0, DONE=0
- SOURCE: ソース変更または部分対応あり。未コンパイル・未実画面。
- BASE: 既存ソースで相当機能を確認。改善完了ではない。
- WAIT: UE実行、素材、仕様確認が必要な残作業。
- OPEN: 今回は未改修。
- DONE: 実行検証済み（現時点で0件）。

変更箇所と検査元を各行の末尾に記載。SOURCEには試作・数値計測・撮影用の追加処理を含む。オフライン検査の合格だけで表示品質を判定しない。予備モデルと実際のリグ付きモデルは別に扱う。

## 首元・頭部

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 001 | 頭部と首のメッシュの継ぎ目 | SOURCE | 頭と胴の接合を生成した胴と頭側の計算式で1,872点照合。実際の頭部は実行時に50辺を測定する。 ／ `WardMode.cpp`・`VisualQA.inl`・`CheckNeck.py` |
| 002 | 首の長さ | SOURCE | 人物に対応する写真で首から肩に広がる高さを検出し、顎下までの長さを補正。6人分の輪郭検査を実施 ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 003 | 首の太さ | SOURCE | 首の前後断面から厚みを補正し、接合部の最下段は固定。首端の太さはUE実機で確認する ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 004 | 首と肩の接続 | SOURCE | 輪郭の実勾配に沿う法線（WardMode.cpp） ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 005 | 頭部と首の肌色 | SOURCE | 予備モデルで制服の陰影を顔に掛けず、顎下だけを合成。肌色の差はゲーム内の照明で確認する。 ／ `WardMode.cpp`・`WardPortrait.h`・`TestAnatomy.cpp` |
| 006 | 首元のテクスチャ境界 | SOURCE | 顔と制服で別の写真を使い、首から襟への切替位置を3制服で検査。別の人物の顎が二重に出るのを防ぐ。 ／ `WardMode.cpp`・`WardPortrait.h`・`TestAnatomy.cpp` |
| 007 | 首のボーン位置 | SOURCE | 頭部の回転支点を人物別に算出。目と髪のローカル位置、首の境界50辺を維持。個別DNAは実機待ち ／ `WardMode.cpp`・`VisualQA.inl`・`CheckNeck.py` |
| 008 | 頭部回転時の変形 | SOURCE | 首回転補償の実メッシュ測定ゲート（UE未検証） ／ `WardMode.cpp`・`VisualQA.inl`・`CheckNeck.py` |
| 009 | 首元のメッシュ貫通 | SOURCE | 接合ギャップ0.05cm以下の検査、衣服全体は目視待ち（UE未検証） ／ `WardMode.cpp`・`VisualQA.inl`・`CheckNeck.py` |
| 010 | 頭部と胴体の法線 | SOURCE | 実メッシュ法線内積0.995以上の撮影時検査（UE未検証） ／ `WardMode.cpp`・`VisualQA.inl`・`CheckNeck.py` |
| 011 | 鎖骨の形状 | SOURCE | 首接合リング外の鎖骨の微小な連続起伏（UE未検証） ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 012 | 胸鎖乳突筋 | SOURCE | 首前側・側面の微小な筋肉起伏、接合点は固定（部分対応、UE未検証） ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 013 | 喉周辺の形状 | SOURCE | 喉中央の微小な起伏、接合点は固定（部分対応、UE未検証） ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 014 | 後頭部から背中への接続 | SOURCE | 後頭部の画像座標を連続補間。まとめ髪の耳下で横方向に変化する量が1行5画素未満か検査。 ／ `WardMode.cpp`・`WardPortrait.h`・`TestAnatomy.cpp` |
| 015 | 顎下の影 | SOURCE | 予備モデルで顎から喉への断面と襟の陰影を修正。女性2人は喉の幅を約7%絞り、首に重なる影を緩和。 ／ `WardMode.cpp`・`WardPortrait.h`・`TestAnatomy.cpp` |
| 016 | 襟と首の隙間 | SOURCE | 首端と襟の接合ギャップ測定、衣服空間の目視待ち（UE未検証） ／ `WardMode.cpp`・`VisualQA.inl`・`CheckNeck.py` |
| 017 | 首のスキニングウェイト | SOURCE | 首の回転補償重みを独立化 ／ `WardMode.cpp`・`VisualQA.inl`・`CheckNeck.py` |
| 018 | 首を傾けた際の崩れ | SOURCE | 首回転時の補償 ／ `WardMode.cpp`・`VisualQA.inl`・`CheckNeck.py` |
| 019 | 首元のLOD | SOURCE | 近景・遠景とも首の開口50辺と肩の頂点を固定。3職種の連結性をC++検証済み。UEの切替境界を要確認 ／ `WardTorsoLOD.h`・`TestTorsoLOD.cpp`・`WardMode.cpp` |
| 020 | 全キャラクター360度確認 | SOURCE | 6人×3制服×12方向・状態の撮影時に、通常素材の横顔と表情用UVが保持されているか検査。216枚の撮影は未実施。 ／ `VisualQA.inl`・`VisualQA.py`・`TestVisualQA.py` |

## 顔・表情

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 021 | 顔の左右バランス | SOURCE | 両目の中心位置・倍率を共通座標で扱い左右の対称性を試験。顔全体のバランスは要確認 ／ `WardOrbits.h`・`TestOrbits.cpp`・`WardMode.cpp` |
| 022 | 目の位置 | SOURCE | 各頂点ごとの回転支点を眼球ごとに統一。視線の回転と逆回転の誤差をC++検証 ／ `WardOrbits.h`・`TestOrbits.cpp`・`WardMode.cpp` |
| 023 | 眼球の大きさ | SOURCE | 眼球を一度元の縦横比で回転して人物別スケールに戻し、法線も逆転置で補正。眼球の半径を検証 ／ `WardOrbits.h`・`TestOrbits.cpp`・`WardMode.cpp` |
| 024 | 瞳の質感 | SOURCE | 虹彩と白目の反射の粗さを分け、白目の強い反射を抑える。角膜の実機確認待ち ／ `Portrait.py`・`WardMode.cpp`・`TestPortraitAssets.py` |
| 025 | まぶたの形状 | SOURCE | 標準表情の補助処理でまぶたの重みを目尻と眉に向けて減らす。個別リグの瞬きは目視待ち ／ `WardOrbits.h`・`TestOrbits.cpp`・`WardMode.cpp` |
| 026 | 瞬き | SOURCE | 閉じる85ms・開く150msの非対称補間。表情LOD時の見え方を確認する ／ `WardExpression.h`・`WardMode.cpp`・`TestExpression.cpp` |
| 027 | 鼻の立体感 | SOURCE | 鼻先と鼻筋の起伏を個別に補間。予備モデルで女性2人の鼻先と顎のつながりを調整。通常リグは元の形状を保持。 ／ `WardPortrait.h`・`WardMode.cpp`・`TestFallbackProjection.py` |
| 028 | 唇の厚さ | SOURCE | 唇の輪郭で実形状の法線を優先。--face-study では口角を固定して最大0.55mm前方へ補正、閉口時の確認待ち ／ `WardOrbits.h`・`TestOrbits.cpp`・`WardMode.cpp` |
| 029 | 口内モデル | SOURCE | 顔の内部頂点候補を利用した陰影比較のみ（--face-study）。歯列・舌の個別モデル作成と開口時の検証は未完了 ／ `WardFaceStudy.h`・`TestFaceStudy.cpp`・`WardMode.cpp` |
| 030 | 歯の質感 | SOURCE | 歯の専用ボーンが90%を超えて影響する口内頂点に限定して象牙色を補間。対象不明なら元の色を保持。実リグ未確認 ／ `Portrait.py`・`WardMode.cpp`・`TestPortraitAssets.py` |
| 031 | 耳の形状 | SOURCE | 耳を正面の引き伸ばしから専用の側面写真へ変更。6人×3制服で正面・側面・後頭部の計2,417,226サンプルに背景の混入なし。実機の左右差は確認待ち。 ／ `WardPortrait.h`・`WardMode.cpp`・`TestFallbackProjection.py` |
| 032 | 眉毛の密度 | SOURCE | --face-study で人物別に眉の濃度を比較。毛束の追加と通常プレイへの適用は保留 ／ `WardFaceStudy.h`・`TestFaceStudy.cpp`・`WardMode.cpp` |
| 033 | 肌の毛穴 | SOURCE | 人物ごとに肌の微細法線の強さを調整し、首端は強度をゼロにする。素材の再生成と目視確認待ち ／ `Portrait.py`・`WardMode.cpp`・`TestPortraitAssets.py` |
| 034 | 肌のラフネス | SOURCE | 首のラフネスを胴体側と補間 ／ `Portrait.py`・`WardMode.cpp`・`TestPortraitAssets.py` |
| 035 | 皮膚の半透明表現 | SOURCE | 既存首素材を複製したSSS比較専用素材生成コード。通常プレイでは無効。実材質生成・色比較待ち（部分対応、UE未検証） ／ `SkinPreview.py`・`VisualQA.inl` |
| 036 | 表情変化時の崩れ | SOURCE | 新しい顔で襟と側面の投影を分離。V4ではUV3に歯のマスクと側面の混合率を保持し表情更新後の値を撮影時に検査。実機で瞬きと口元を確認する。 ／ `WardExpression.h`・`WardMode.cpp`・`TestExpression.cpp` |
| 037 | 疲労時の表情 | SOURCE | HPと経過時間による眉・目・呼吸の疲労表情（UE未検証） ／ `WardExpression.h`・`WardMode.cpp`・`TestExpression.cpp` |
| 038 | 緊張時の表情 | SOURCE | ため・ダッシュ・投擲に応じて眉とまぶたを絞り、力を抜くまでの時間を分けた ／ `WardExpression.h`・`WardMode.cpp`・`TestExpression.cpp` |
| 039 | リップシンク | SOURCE | Tools/SpeechPreview.py で指定したローカルWAVの音量に顎・下唇を連動。音素ごとの口形は未対応。UE上の発話と口のタイミングは未確認 ／ `SpeechPreview.py`・`TestSpeechPreview.py` |
| 040 | 無表情時の自然さ | SOURCE | 待機時の笑みを弱め、眉の動きと視線をゆっくり変化させる ／ `WardExpression.h`・`WardMode.cpp`・`TestExpression.cpp` |

## 体格・人体

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 041 | 頭身 | SOURCE | 基準身長を選択人物に固定し、衣装の変更による身長変化を解消。6人×3衣装で数値検査 ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 042 | 肩幅 | SOURCE | 6人物別の肩幅、関節位置と胴の連動。首リング不変（UE未検証） ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 043 | 胸部 | SOURCE | 6人物別の胸部の奥行きと幅（UE未検証） ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 044 | 背中 | SOURCE | 背中の断面法線 ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 045 | 腰の位置 | SOURCE | 骨盤位置を左右の太腿の断面から補間。白衣に隠れた部分は最初の可視断面を使用 ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 046 | 腕の長さ | SOURCE | 左右の肩と肘を写真の断面中心に合わせる。腕を曲げた際の実際の長さと貫通を要確認 ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 047 | 上腕の太さ | SOURCE | 上腕の断面を前後と上下から最大4％補正。肘から下は変更しない ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 048 | 肘の形状 | SOURCE | 肘の断面法線と曲げ更新 ／ `WardDetailsData.h`・`WardDetails.inl`・`TestDetails.cpp`・`WardMode.cpp` |
| 049 | 手首の接続 | SOURCE | 手首から手のひらまで奥行きを連続補間。左右の指の根元をC++検証、実写比較待ち ／ `WardDetailsData.h`・`WardDetails.inl`・`TestDetails.cpp`・`WardMode.cpp` |
| 050 | 手の大きさ | SOURCE | 人物別の手幅と掌の断面を調整。手足の前後144断面をC++検証 ／ `WardDetailsData.h`・`WardDetails.inl`・`TestDetails.cpp`・`WardMode.cpp` |
| 051 | 指の長さ | SOURCE | 本編に5指を生成、長さを体格に合わせて調整。手のプレビュー36枚で別モデルの屈伸も検査可能 ／ `WardDetailsData.h`・`WardDetails.inl`・`TestDetails.cpp`・`WardMode.cpp` |
| 052 | 指関節 | SOURCE | 本編は指を軽く曲げた固定形状。独立した手プレビューは3姿勢に対応。本編への関節リグ組込みは未完了 ／ `WardDetailsData.h`・`WardDetails.inl`・`TestDetails.cpp`・`WardMode.cpp` |
| 053 | 爪 | SOURCE | 本編の指先に爪の形状を追加。独立プレビューの爪は指関節に追従。貫通の実機確認待ち ／ `WardDetailsData.h`・`WardDetails.inl`・`TestDetails.cpp`・`WardMode.cpp` |
| 054 | 脚の長さ | SOURCE | 腰・膝・足裏の距離を保ち、靴底位置の1行のずれを補正。走行中の接地はUE実機待ち ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 055 | 膝の形状 | SOURCE | 連続スキニングの膝、重複キャップを除去 ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 056 | 足首 | SOURCE | 靴と足首の形状を滑らかに補間（部分対応、UE未検証） ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 057 | 足の大きさ | SOURCE | 人物ごとの奥行きと前後の写真から靴の幅・長さを算出。18組でテスト ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 058 | 年齢別の体格 | SOURCE | 6人×3制服の肩関節間隔・首幅・身長比を数値比較。年齢の設定資料がないため年齢は推定せず、体格が演出に合うかは目視待ち。 ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 059 | 人物別シルエット | SOURCE | 首を固定したまま人物ごとの胴幅・奥行き・手の幅を変更 ／ `WardBodyData.h`・`TestBodyProfile.cpp`・`WardMode.cpp` |
| 060 | 全身プロポーション検証 | SOURCE | 全身の撮影モードを実装（実機未実行） ／ `VisualQA.inl`・`VisualQA.py`・`TestVisualQA.py` |

## 衣服・髪

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 061 | 患者衣の生地 | SOURCE | 患者衣の布に微細な陰影を追加。襟と首の色を維持 ／ `WardClothing.h`・`WardMode.cpp`・`TestClothing.cpp` |
| 062 | 患者衣の襟元 | SOURCE | 襟と同一UV・肌色・粗さ ／ `WardMode.cpp`・`WardPortrait.h`・`TestAnatomy.cpp` |
| 063 | 衣服と皮膚の貫通 | SOURCE | 首の固定化と膝の重複面除去（全衣服は未検証） ／ `WardClothing.h`・`WardMode.cpp`・`TestClothing.cpp` |
| 064 | 袖口 | SOURCE | 袖の断面法線改善 ／ `WardClothing.h`・`WardMode.cpp`・`TestClothing.cpp` |
| 065 | 衣服のシワ | SOURCE | 腰回りの折れ目に沿って法線と陰影を補正。UVと頂点位置は固定 ／ `WardClothing.h`・`WardMode.cpp`・`TestClothing.cpp` |
| 066 | 縫い目 | SOURCE | 裾、前立て、白衣の縫い目に陰影を追加。襟と側面を除外 ／ `WardClothing.h`・`WardMode.cpp`・`TestClothing.cpp` |
| 067 | ボタン | SOURCE | 元画像で確認した患者衣4個と白衣3個のボタン付近の法線を補正。看護師服には追加しない ／ `WardClothing.h`・`WardMode.cpp`・`TestClothing.cpp` |
| 068 | 衣服の使用感 | SOURCE | 襟・肌を避けた胴体布の微細な色ムラ（部分対応）（UE未検証） ／ `WardClothing.h`・`WardMode.cpp`・`TestClothing.cpp` |
| 069 | 衣服物理 | SOURCE | 歩行と被弾の減衰応答で袖・ズボンを最大2.4mm変位。演出軽減時は停止。布の衝突計算は未対応 ／ `WardSecondary.h`・`WardMode.cpp`・`TestSecondary.cpp` |
| 070 | 看護師制服 | SOURCE | 看護師の名札、袖・膝の変形改善 ／ `WardClothing.h`・`WardMode.cpp`・`TestClothing.cpp` |
| 071 | 医師白衣 | SOURCE | 医師の名札、袖・膝の変形改善 ／ `WardClothing.h`・`WardMode.cpp`・`TestClothing.cpp` |
| 072 | 職員名札 | SOURCE | 職員バッジを追加 ／ `WardClothing.h`・`WardMode.cpp`・`TestClothing.cpp` |
| 073 | 靴の質感 | SOURCE | 履き口を避け甲の折れ目と反射を法線で調整。実機の材質比較待ち ／ `WardDetailsData.h`・`WardDetails.inl`・`TestDetails.cpp`・`WardMode.cpp` |
| 074 | 靴底 | SOURCE | 靴底と周囲を連続的に暗くし、ゴムの縁を表現。接地時の見え方は要確認 ／ `WardDetailsData.h`・`WardDetails.inl`・`TestDetails.cpp`・`WardMode.cpp` |
| 075 | 靴下 | SOURCE | 足首の輪郭と靴下の色を生成。制服・人物ごとの境界を目視確認する ／ `WardDetailsData.h`・`WardDetails.inl`・`TestDetails.cpp`・`WardMode.cpp` |
| 076 | 髪の生え際 | SOURCE | 生え際から約1cmの範囲で毛の太さ・長さを連続補間。実際の輪郭はGroom再生成待ち ／ `WardHair.inl`・`WardGroomBinding.h`・`WardHairProfile.h`・`Portrait.py` |
| 077 | 髪と頭皮の隙間 | SOURCE | 毛根を頭皮内に約1mm埋め、生え際のみ追加補正。頭部回転・髪の揺れで浮きがないか実機で検査する ／ `WardHair.inl`・`WardGroomBinding.h`・`WardHairProfile.h`・`Portrait.py` |
| 078 | 髪の揺れ | SOURCE | 頭頂付近を支点に髪型別の揺れを付与。演出軽減時は停止。個々の毛束シミュレーションは未導入 ／ `WardSecondary.h`・`WardMode.cpp`・`TestSecondary.cpp` |
| 079 | 髪の光沢 | SOURCE | 人物別に毛髪の粗さを0.44～0.54で調整。反射比較はGroom再生成待ち ／ `WardHair.inl`・`WardGroomBinding.h`・`WardHairProfile.h`・`Portrait.py` |
| 080 | 髪型追加 | SOURCE | 悠用の七三分けを追加。-WardSidePart または比較用 --side-part で選択。Groom生成と表示は未検証 ／ `WardHair.inl`・`WardGroomBinding.h`・`WardHairProfile.h`・`Portrait.py` |

## アニメーション

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 081 | 待機動作 | SOURCE | 待機時だけ腕に小さな姿勢変化を加え、ダッシュ・投擲・演出軽減時には抑制する ／ `WardSecondary.h`・`WardMode.cpp`・`TestSecondary.cpp` |
| 082 | 呼吸動作 | SOURCE | 歩行と疲労で呼吸の速さを変え、腕と顎の位相を合わせる ／ `WardSecondary.h`・`WardMode.cpp`・`TestSecondary.cpp` |
| 083 | 歩行 | SOURCE | 歩行位相を正規化 ／ `Locomotion.inl`・`WardMode.cpp`・`WardSecondary.h` |
| 084 | 走行 | SOURCE | 走行位相を正規化 ／ `Locomotion.inl`・`WardMode.cpp`・`WardSecondary.h` |
| 085 | 方向転換 | SOURCE | 方向転換時に目線と頭部が別々の速さで追従。入力方向と移動判定は維持 ／ `Locomotion.inl`・`WardMode.cpp`・`WardSecondary.h` |
| 086 | 歩行の足滑り | SOURCE | 体格スケールに合う接地高さ・位相補間（IKはなし） ／ `Locomotion.inl`・`WardMode.cpp`・`WardSecondary.h` |
| 087 | 床への接地 | SOURCE | 脚の実寸に合わせた接地高さ ／ `Locomotion.inl`・`WardMode.cpp`・`WardSecondary.h` |
| 088 | 腕振り | SOURCE | 曲げ面の連続性と同一姿勢の再計算省略 ／ `Locomotion.inl`・`WardMode.cpp`・`WardSecondary.h` |
| 089 | 首振り | SOURCE | 首の固定化・補間 ／ `WardExpression.h`・`WardMode.cpp`・`TestExpression.cpp` |
| 090 | 視線追従 | SOURCE | 実ターゲットへの眼球視線 ／ `WardExpression.h`・`WardMode.cpp`・`TestExpression.cpp` |
| 091 | 頭部回転範囲 | SOURCE | 首の振り幅を左右16度以内に制限し、真後ろの対象に向けて急反転しないようにした ／ `WardExpression.h`・`WardMode.cpp`・`TestExpression.cpp` |
| 092 | 着席 | SOURCE | オリジナル補間キー3点の着席姿勢（QAプレビューのみ）（UE未検証） ／ `WardPoseData.h`・`WardMode.cpp`・`VisualQA.inl`・`TestPose.cpp` |
| 093 | 立ち上がり | SOURCE | オリジナル補間キー3点の立ち上がり姿勢（QAプレビューのみ）（UE未検証） ／ `WardPoseData.h`・`WardMode.cpp`・`VisualQA.inl`・`TestPose.cpp` |
| 094 | ベッドに横になる | SOURCE | オリジナル横臥姿勢（QAプレビュー用ベッド）（UE未検証） ／ `WardPoseData.h`・`WardMode.cpp`・`VisualQA.inl`・`TestPose.cpp` |
| 095 | 寝返り | SOURCE | オリジナル寝返り姿勢（QAプレビューのみ）（UE未検証） ／ `WardPoseData.h`・`WardMode.cpp`・`VisualQA.inl`・`TestPose.cpp` |
| 096 | ドアを開ける | SOURCE | 西棟診察室の背景用自動扉を距離に応じて開閉。演出軽減時は開いたまま。手での操作、入室は未実装 ／ `WardPoseData.h`・`WardMode.cpp`・`VisualQA.inl`・`TestPose.cpp` |
| 097 | 物を拾う | SOURCE | オリジナル拾う動作（QAプレビュー用小物）（UE未検証） ／ `WardPoseData.h`・`WardMode.cpp`・`VisualQA.inl`・`TestPose.cpp` |
| 098 | 驚く | SOURCE | 被弾時のまばたき、眉・顎を上げた驚き、待機表情への復帰を補間 ／ `WardExpression.h`・`WardMode.cpp`・`TestExpression.cpp` |
| 099 | モーション間の遷移 | SOURCE | 速度による歩行・走行の連続混合 ／ `Locomotion.inl`・`WardMode.cpp`・`WardSecondary.h` |
| 100 | 複数アニメーションの破綻 | SOURCE | 膝と肘を独立して変形、回帰テストを追加 ／ `Locomotion.inl`・`WardMode.cpp`・`WardSecondary.h` |

## 病室・病棟

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 101 | 壁材 | SOURCE | 上壁と腰壁で塗装の粗さを分離。環境7条件での比較待ち ／ `WardFinishes.h`・`WardMode.cpp`・`TestFinishes.cpp` |
| 102 | 壁紙の経年劣化 | SOURCE | オリジナル壁面摩耗のRGBA生成（UE未検証） ／ `WardFinishes.h`・`WardMode.cpp`・`TestFinishes.cpp` |
| 103 | 床材 | SOURCE | 2種類の床タイルでビニル床の粗さを変更。配置を保ち、別々にインスタンス化 ／ `WardFinishes.h`・`WardMode.cpp`・`TestFinishes.cpp` |
| 104 | 天井ディテール | SOURCE | 天井の格子・照明・換気口など269部品の描画を集約。俯瞰と肩越しの切替を要確認 ／ `WardFinishes.h`・`WardMode.cpp`・`TestFinishes.cpp` |
| 105 | 病室ドア | SOURCE | 開いた状態のスライド扉パネル（UE未検証） ／ `Bays.inl`・`WardMode.cpp` |
| 106 | ドアノブ | SOURCE | 通路外にスライド扉の取っ手を追加（UE未検証） ／ `Bays.inl`・`WardMode.cpp` |
| 107 | 病室番号 | SOURCE | 301〜306の物理番号表示 ／ `Bays.inl`・`WardMode.cpp` |
| 108 | ベッド | SOURCE | ベッドの縁ディテール追加 ／ `WardLinen.h`・`Bays.inl`・`TestLinen.cpp`・`WardMode.cpp` |
| 109 | マットレス | SOURCE | ベッド6台の範囲内に上下の縁取りを追加。元の衝突範囲を維持 ／ `WardLinen.h`・`Bays.inl`・`TestLinen.cpp`・`WardMode.cpp` |
| 110 | シーツのシワ | SOURCE | ベッド6台で異なる寝具のしわと端の折り返しを立体化し、縫い目の法線を接続。実機のちらつき、寝具と柵の隙間を要確認 ／ `WardLinen.h`・`Bays.inl`・`TestLinen.cpp`・`WardMode.cpp` |
| 111 | 枕 | SOURCE | 枕端の丸み ／ `WardLinen.h`・`Bays.inl`・`TestLinen.cpp`・`WardMode.cpp` |
| 112 | カーテン透過 | SOURCE | 部分対応：プライバシーを維持した布の逆光風マテリアル。透過させない（UE未検証） ／ `Atmosphere.py`・`WardMode.cpp` |
| 113 | 窓ガラス | SOURCE | 部分対応：既存窓画像を維持し半透明光沢レイヤー（UE未検証） ／ `Atmosphere.py`・`WardMode.cpp` |
| 114 | 窓枠 | SOURCE | 窓の縦・横フレーム ／ `Bays.inl`・`WardMode.cpp` |
| 115 | 床と壁の接合 | SOURCE | 壁の巾木 ／ `WardFinishes.h`・`WardMode.cpp`・`TestFinishes.cpp` |
| 116 | 家具配置 | SOURCE | ラウンジの家具・障害物に移動、カメラ、投射物の当たり判定を追加 ／ `Bays.inl`・`WardMode.cpp` |
| 117 | 壁面の傷や汚れ | SOURCE | オリジナルの壁面汚れ・擦り傷を生成（UE未検証） ／ `WardFinishes.h`・`WardMode.cpp`・`TestFinishes.cpp` |
| 118 | 時計 | SOURCE | 病棟のアナログ時計 ／ `Bays.inl`・`WardMode.cpp` |
| 119 | 生活感 | SOURCE | 各病室のリネン・掲示小物を追加 ／ `WardLinen.h`・`Bays.inl`・`TestLinen.cpp`・`WardMode.cpp` |
| 120 | 建築スケール | SOURCE | 病室間隔530cm、開口部の目印213×238cmを共通化。視覚的な縮尺は要確認 ／ `Bays.inl`・`WardMode.cpp` |

## 廊下・施設

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 121 | 廊下幅 | SOURCE | 廊下の左右に入口を塞がない誘導帯を配置。歩ける幅と衝突判定は維持 ／ `WardCorridor.h`・`WardMode.cpp`・`TestCorridor.cpp` |
| 122 | 廊下奥行き | SOURCE | 頭上の見出しと奥行きを示す目印を追加。肩越し時の見え方を要確認 ／ `WardCorridor.h`・`WardMode.cpp`・`TestCorridor.cpp` |
| 123 | ナースステーション | SOURCE | ナースステーション周辺の時計・案内 ／ `Bays.inl`・`WardMode.cpp` |
| 124 | 受付 | SOURCE | 受付のカウンター前板、台座、サイン、書類、呼び鈴を配置 ／ `Bays.inl`・`WardMode.cpp` |
| 125 | 診察室 | SOURCE | 西棟背景と診察台・机の独立プレビュー。入室と衝突判定は未対応 ／ `WardWing.h`・`Bays.inl`・`FacilityQA.inl`・`WardMode.cpp` |
| 126 | 談話室 | SOURCE | ラウンジを選択可能。家具、復帰位置、カメラ判定のC++検証を追加。UE実機待ち ／ `WardWing.h`・`Bays.inl`・`FacilityQA.inl`・`WardMode.cpp` |
| 127 | 食堂 | SOURCE | 西棟の食堂と別撮影用の椅子・テーブル・配膳台を追加。独立した対戦マップ化は未実施 ／ `WardWing.h`・`Bays.inl`・`FacilityQA.inl`・`WardMode.cpp` |
| 128 | トイレ | SOURCE | トイレの便器・目隠し壁の独立プレビュー。専用素材と本編組込み待ち（部分対応、UE未検証） ／ `WardWing.h`・`Bays.inl`・`FacilityQA.inl`・`WardMode.cpp` |
| 129 | 洗面台 | SOURCE | 西棟と施設プレビューの洗面台・蛇口。水と鏡の映り込みは未検証 ／ `WardWing.h`・`Bays.inl`・`FacilityQA.inl`・`WardMode.cpp` |
| 130 | 階段 | SOURCE | 西棟背景と独立した階段プレビューを追加。移動・衝突判定は未対応 ／ `WardWing.h`・`Bays.inl`・`FacilityQA.inl`・`WardMode.cpp` |
| 131 | 手すり | SOURCE | 西棟階段の傾斜に沿う連続手すりと支柱を追加。接地を実画面で確認する ／ `WardWing.h`・`Bays.inl`・`FacilityQA.inl`・`WardMode.cpp` |
| 132 | エレベーター | SOURCE | 西棟背景の閉じた扉、階表示、操作盤と独立プレビュー。乗降は未実装 ／ `WardWing.h`・`Bays.inl`・`FacilityQA.inl`・`WardMode.cpp` |
| 133 | 非常口表示 | SOURCE | EXITサイン ／ `Bays.inl`・`WardMode.cpp` |
| 134 | 案内板 | SOURCE | 病室案内 ／ `Bays.inl`・`WardMode.cpp` |
| 135 | 消火器 | SOURCE | 操作範囲外に壁付け消火器と表示を追加（実画面待ち） ／ `Bays.inl`・`WardMode.cpp` |
| 136 | 医療ワゴン | SOURCE | 移動ワゴンのキャスター、トレイ、ラベルを調整。47部品を9グループに集約 ／ `Bays.inl`・`WardMode.cpp` |
| 137 | 書類・クリップボード | SOURCE | 部分対応：壁面掲示用の書類風ディテール ／ `Bays.inl`・`WardMode.cpp` |
| 138 | 配管・換気口 | SOURCE | 吊り配管と支持具を追加し換気口のルーバー110個を集約。表示の確認待ち ／ `Bays.inl`・`WardMode.cpp` |
| 139 | 掲示板 | SOURCE | 病室掲示パネル ／ `Bays.inl`・`WardMode.cpp` |
| 140 | 屋外外観 | SOURCE | 中庭と遠景、昼夜の外観プレビューを追加。屋外での対戦には未対応 ／ `WardWing.h`・`Bays.inl`・`FacilityQA.inl`・`WardMode.cpp` |

## 照明

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 141 | Lumenまたは照明システム | SOURCE | 既存DX11を維持し照明プリセット追加（Lumen未適用） ／ `WardMode.cpp`・`Options.inl` |
| 142 | 間接光 | SOURCE | 西壁に色付きの補助照明2灯を加え反射光を近似。実際の間接光計算には未対応 ／ `WardMode.cpp`・`Options.inl` |
| 143 | 顔の影 | SOURCE | 顔の法線と照明プリセット ／ `WardMode.cpp`・`Options.inl` |
| 144 | 首元の接触影 | SOURCE | 首のマテリアル・法線 ／ `WardMode.cpp`・`WardPortrait.h`・`TestAnatomy.cpp` |
| 145 | 蛍光灯色温度 | SOURCE | 部分対応：照明プリセットの色補間 ／ `WardMode.cpp`・`Options.inl` |
| 146 | 病室照明 | SOURCE | 照明の強度プリセット ／ `WardMode.cpp`・`Options.inl` |
| 147 | 廊下暗部 | SOURCE | 部分対応：暗部の調整候補となる明るいプリセット ／ `WardMode.cpp`・`Options.inl` |
| 148 | 自然光方向 | SOURCE | 明るい照明設定で窓方向からのみスポット照明（UE未検証） ／ `WardMode.cpp`・`Options.inl` |
| 149 | 昼間照明 | SOURCE | 部分対応：明るい照明プリセット（太陽光ではない） ／ `WardMode.cpp`・`Options.inl` |
| 150 | 夜間照明 | SOURCE | 既存夜間照明を選択可能 ／ `WardMode.cpp`・`Options.inl` |
| 151 | 非常灯 | SOURCE | 点滅なしの非常灯色プリセット ／ `WardMode.cpp`・`Options.inl` |
| 152 | 懐中電灯の範囲 | SOURCE | 肩越し視点の任意懐中電灯（距離950cm、コーン設定）（UE未検証） ／ `WardMode.cpp`・`Options.inl` |
| 153 | 懐中電灯の影 | SOURCE | 懐中電灯の影は中・高品質で有効（UE未検証） ／ `WardMode.cpp`・`Options.inl` |
| 154 | 金属反射 | SOURCE | つや消し金属のメタリック0.88、粗さ0.29。光源下の反射を要確認 ／ `WardFinishes.h`・`WardMode.cpp`・`TestFinishes.cpp` |
| 155 | 床反射 | SOURCE | 床反射の粗さを0.34と0.38に分けた。夜間の反射を実画面で確認する ／ `WardFinishes.h`・`WardMode.cpp`・`TestFinishes.cpp` |
| 156 | ガラス反射 | SOURCE | 部分対応：Fresnel角度依存のガラス風反射・光沢。実反射は未検証（UE未検証） ／ `Atmosphere.py`・`WardMode.cpp` |
| 157 | 白飛び | SOURCE | 人物と環境の輝度251～255の画素比率を記録。意図した光源と白飛びの判定は実機待ち ／ `VisualQA.py`・`TestVisualQA.py` |
| 158 | 黒つぶれ | SOURCE | 人物と環境の輝度0～4の画素比率を記録し新旧を比較可能にした。暗部の視認性は判定待ち ／ `VisualQA.py`・`TestVisualQA.py` |
| 159 | 自動露出 | SOURCE | -WardAdaptExposure で照明と懐中電灯に応じてEV補正を徐々に適用。平均輝度追従は未導入 ／ `WardMode.cpp`・`Options.inl` |
| 160 | 照明による肌色変化 | SOURCE | 7照明・演出モードの顔を固定カメラで取得するQA（UE未検証） ／ `WardMode.cpp`・`Options.inl` |

## 演出

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 161 | 局所霧 | SOURCE | 部分対応：任意の低密度の高さ霧。局所霧ではない（UE未検証） ／ `WardMode.cpp`・`Options.inl` |
| 162 | 埃 | SOURCE | 32個のインスタンス化した埃、映画風のみ（UE未検証） ／ `WardMode.cpp`・`Options.inl` |
| 163 | 蛍光灯の明滅 | SOURCE | 部分対応：1光源の3%以内の緩やかな変動。急な点滅なし（UE未検証） ／ `WardMode.cpp`・`Options.inl` |
| 164 | 遠方の影 | SOURCE | 遠景の建物の陰影、西棟の装飾の距離制御、低品質時に小物の影を停止。UEで確認する ／ `WardWing.h`・`Bays.inl`・`FacilityQA.inl`・`WardMode.cpp` |
| 165 | 窓の雨粒 | SOURCE | 任意窓雨粒をインスタンス化、既定オフ（UE未検証） ／ `Atmosphere.py`・`WardMode.cpp` |
| 166 | 雨粒の流れ | SOURCE | 雨粒の落下・再配置を10Hz更新（UE未検証） ／ `Atmosphere.py`・`WardMode.cpp` |
| 167 | 窓の曇り | SOURCE | 窓レイヤーのHazeを雨設定で変更（UE未検証） ／ `Atmosphere.py`・`WardMode.cpp` |
| 168 | 夜間外景 | SOURCE | 中庭・夜景の背景と昼夜の外観比較。西棟を環境撮影に追加 ／ `WardWing.h`・`Bays.inl`・`FacilityQA.inl`・`WardMode.cpp` |
| 169 | 停電 | SOURCE | 部分対応：消灯風低照度プリセット。ゲームイベントではない（UE未検証） ／ `WardMode.cpp`・`Options.inl` |
| 170 | 非常灯切り替え | SOURCE | 設定から非常灯プリセットに切り替え（停電演出ではない） ／ `WardMode.cpp`・`Options.inl` |
| 171 | 色調補正 | SOURCE | 任意の軽い彩度補正、軽減時はなし（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 172 | 被写界深度 | SOURCE | 映画風かつ高品質のときだけ焦点4.5m・F5.6。演出軽減で解除。診察室比較あり ／ `Options.inl`・`WardMode.cpp` |
| 173 | ブルーム | SOURCE | ブルーム強度低減 ／ `Options.inl`・`WardMode.cpp` |
| 174 | モーションブラー | SOURCE | -WardMotionBlur 指定かつ映画風・高品質時に限定。演出軽減では無効。描画設定の実機計測待ち ／ `Options.inl`・`WardMode.cpp` |
| 175 | 画面ノイズ | SOURCE | 任意の低強度フィルムグレイン、軽減時なし（UE未検証） ／ `Options.inl`・`WardMode.cpp` |
| 176 | ビネット | SOURCE | ビネット強度低減 ／ `Options.inl`・`WardMode.cpp` |
| 177 | カメラ揺れ | SOURCE | 演出軽減で揺れを抑止 ／ `WardMode.cpp`・`Options.inl` |
| 178 | カメラ壁貫通 | SOURCE | 家具と壁による移動・カメラ短縮、復帰、ラウンジ遮蔽をC++で検証。実画面確認待ち ／ `WardCorridor.h`・`WardMode.cpp`・`TestCorridor.cpp` |
| 179 | 場面転換 | SOURCE | 役選択/対戦移行の0.22秒非点滅フェード（UE未検証） ／ `WardMode.cpp`・`Options.inl` |
| 180 | 点滅軽減・演出強度 | SOURCE | 演出軽減設定 ／ `WardMode.cpp`・`Options.inl` |

## 品質・最適化

| ID | 課題 | 状態 | 根拠・残作業 |
|---:|---|---|---|
| 181 | キャラクターポリゴン | SOURCE | 遠距離の胴体は職種別に9150→6650、8450→6050、11050→8650三角形。頭部の計数は実データ待ち ／ `WardTorsoLOD.h`・`TestTorsoLOD.cpp`・`WardMode.cpp` |
| 182 | Nanite適用可否 | SOURCE | 既定のDX11を維持し、WardTestで実際のRHIとNanite設定値を記録。個別メッシュの対応は未確認 ／ `DefaultEngine.ini`・`WardMode.cpp`・`AssetAudit.py` |
| 183 | テクスチャ解像度 | SOURCE | 従来のスキャン9枚と新規の顔原画3枚を別に検査。新規の3枚は各1254×1254。GPU負荷は未測定。 ／ `DefaultEngine.ini`・`WardMode.cpp`・`AssetAudit.py` |
| 184 | テクスチャストリーミング | SOURCE | テクスチャストリーミング設定とプール容量の実行時記録を追加。原画は常駐のまま。端末上の測定待ち ／ `DefaultEngine.ini`・`WardMode.cpp`・`AssetAudit.py` |
| 185 | キャラクターLOD | SOURCE | 胴体を画質別に8/10.5/13.5mで簡略化、復帰は1.6m手前。表情更新は距離で約30/15/10Hz。実機計測待ち ／ `WardTorsoLOD.h`・`TestTorsoLOD.cpp`・`WardMode.cpp` |
| 186 | 背景LOD | SOURCE | 西棟の細部を12.5～15.5mで距離制御。低品質時は24cm以下の静的小物を23.5mで非表示 ／ `WardWing.h`・`Bays.inl`・`FacilityQA.inl`・`WardMode.cpp` |
| 187 | マテリアル数 | SOURCE | 色と発光量の正確な値で材質を共有。天井・配管・ベッド周辺・受付の408部品は22グループ、14種の材質キー。実描画数は要計測 ／ `WardMode.cpp` |
| 188 | 描画コール | SOURCE | 728個の床部品を2インスタンスグループ化 ／ `WardMode.cpp` |
| 189 | シャドウ負荷 | SOURCE | 床の影を投影しない、受影は保持 ／ `WardMode.cpp` |
| 190 | パーティクル負荷 | SOURCE | 雨粒・埃をインスタンス化・10Hz更新・既定無描画、実性能測定待ち（UE未検証） ／ `WardMode.cpp` |
| 191 | GPUメモリ計測 | SOURCE | Windows WDDMのプロセス別測定と、対応するNVIDIA機でのデバイス全体の測定を分離。実測待ち ／ `MeasureResources.py`・`Benchmark.py` |
| 192 | CPU・GPU計測 | SOURCE | 部分対応：GPU/フレームタイム計測、別測定のCPU累積秒・プロセスメモリ採取コード（実機未実行） ／ `Benchmark.py`・`CompareBench.py`・`TestCompareBench.py` |
| 193 | 品質設定 | SOURCE | 品質設定3段階 ／ `Options.inl`・`SettingsRules.h`・`TestSettingsRules.cpp` |
| 194 | 低スペック検証 | SOURCE | 部分対応：低・中・高品質と解像度別ベンチマーク。実機未実行（UE未検証） ／ `Benchmark.py`・`CompareBench.py`・`TestCompareBench.py` |
| 195 | FPS検証 | SOURCE | FPS集計・不正値検出 ／ `Benchmark.py`・`CompareBench.py`・`TestCompareBench.py` |
| 196 | 異なる解像度 | SOURCE | 複数解像度ベンチマーク ／ `Benchmark.py`・`CompareBench.py`・`TestCompareBench.py` |
| 197 | メッシュ貫通総点検 | SOURCE | 実メッシュ首接合、四肢回帰、姿勢90画面の検査コード（UE未検証） ／ `VisualQA.inl`・`VisualQA.py`・`TestVisualQA.py` |
| 198 | 全マップ不具合 | SOURCE | 病棟・ラウンジの対戦ロジックと障害物検査。専用の施設プレビューは対戦マップに含めない。実機操作待ち ／ `QA.inl`・`TestGameplay.py`・`TestBays.py` |
| 199 | 修正前後比較 | SOURCE | 人物216、環境28、姿勢90、施設16、手36の計386枚。人物の旧版との比較と首接合の実測はWindows待ち ／ `GraphicsReview.py`・`VisualQA.py`・`TestGraphicsReview.py` |
| 200 | 最終ビルド品質検証 | SOURCE | VerifyGraphics59.cmd でEditor・Shipping・専用386画面・通常20画面・180試合・性能測定を実行可能。実機未検証 ／ `VerifyGraphics59.cmd`・`VerifyGraphics59.py`・`TestVerifyGraphics59.py` |
