# WARD 03 ｜ UE 5.9 の画面検証

## Windows で検証を始める

UE 5.9 用の作業コピーで行う。UE 5.8 側の生成済み素材や配布版は別に保管する。対応する Visual Studio C++ ツール、Windows SDK、MetaHuman Creator Core Data、Python 3.10 が必要。UE を標準外の場所に入れた場合だけ WARD_ENGINE を指定する。

```bat
py -3.10 -m pip install "Pillow>=10,<12"
py -3.10 Tools\EnginePath.py
VerifyGraphics59.cmd --watch
```

- 初回はすぐに開始する。1回だけ実行する場合は `--watch` を外す。監視時はソースや素材の変更後に再実行する。同じ入力で失敗を繰り返さない。終了は Ctrl+C。
- ローカル用の標準リグにも対応。Epic のクラウド自動リグ依頼や Steam への送信は行わない。個別リグが必要な出荷検査は [SteamRelease59.md](SteamRelease59.md) を参照。
- 生成元または生成物に変更があれば、既知の生成物を `Saved/Graphics59/<実行ID>/backup` へ移して作り直す。ビルド工程での失敗時には元の生成物を戻す。個別の顔データは退避対象に含めない。
- 進捗と失敗した工程は `Saved/Graphics59/last.json` に記録する。実行ごとの記録は同じ親フォルダーの実行IDの下に残る。自動検査の合格状態は `passed_pending_visual_review`。実画面の判定は未承認のまま残る。

## 画面と計測

| 検査 | 内容 | 枚数 |
|---|---|---:|
| VisualQA | 6人 × 3衣装 × 正面・左右・背面・上下・全身静止・歩行・走行・被弾 | 180 |
| EnvironmentQA | 照明・天候・演出軽減など7条件 × 顔・窓・受付・西棟 | 28 |
| PoseQA | 6人 × 5動作 × 3位相 | 90 |
| FacilityQA | 診察室、食堂、洗面所、階段、昇降機、外観昼夜、診察室の焦点比較 × 2視点 | 16 |
| HandQA | 6体型 × 3ポーズ × 2視点 | 36 |

- 専用350枚に加えて通常プレイ20枚を別途検査する。施設・手・姿勢には独立したプレビューが含まれる。実際の対戦操作と差があるため両方を確認する。
- `last.json` の `stage` が新しい実行先。各検査の `manifest.json` と `Saved/Screenshots/Windows` に記録する。専用350枚の一覧は実行先の `GraphicsReview.html`。前回分を並べるには `VerifyGraphics59.cmd --baseline "前回の実行先"`。撮影条件が一致するものを対応付ける。
- 人物ごとに `VisualQA/Saved/VisualSeam.csv` の首50点のギャップが0.05 cm以下、法線の内積が0.995以上であることを検査。顔色、襟の貫通、法線の境界、髪の浮きは目視でも確認する。人物・環境は輝度0～4と251～255の画素比率を併記。夜間や点光源での暗部・明部は構図に応じて判断する。
- シリーズ90試合と対戦条件別90試合、標準ベンチマーク、解像度2種 × 画質3種 × 髪の有無の12条件を計測。GPU計測が取得できない場合は未測定とする。
- 項目を完了にする前に [200項目の台帳](GRAPHICS_TASKS.md) に検証した版と、対応する実画像・計測結果の参照先を残す。出力はローカルのため、別の環境でレビューする場合は該当する実行先も保管する。

## 任意の比較実験

眉と口内の候補範囲の色を検証する場合は、パッケージ後に `py -3.10 Tools\VisualQA.py "実行先\Windows\Ward.exe" "Saved\FaceStudy-01" --face-study --baseline "実行先\VisualQA\Saved"` を使う。眉や口内の対象が見つからない場合は中止する。歯列・舌の造形は別作業。

皮膚の散乱表現は、UEエディターで `Tools/SkinPreview.py` を実行して比較専用素材を作成し、再パッケージ後に上記の `--face-study` を `--skin-preview` に変え、別の出力先で比較する。いずれの比較用表現も通常の対戦では無効。

## UE を使わない検証

`python -B Tools/OfflineGraphicsLoop.py --require-native` でPython、C++17、対戦ロジック、画像検査用の合成データ、200個のIDを検査する。GitHub Actions でも同じコマンドを使う。`--watch` はファイル変更を監視し、結果を `Saved/GraphicsOffline/last.json` に記録する。画面の承認やソース修正を自動で行う仕組みは含まない。
