# グラフィック性能・静的調査

2026-12-26。元のPNG全9枚をデコードして確認した画像寸法。RGBA8換算はベースレベルのみの理論値であり、UEの実GPU使用量・圧縮・ミップ込みではない。

| 素材 | 解像度 | RGBA8相当 MiB |
|---|---:|---:|
| Art/Scan0.png | 1254×1254 | 6.00 |
| Art/Scan1.png | 1254×1254 | 6.00 |
| Art/Scan2.png | 1254×1254 | 6.00 |
| Art/Scan3.png | 2172×724 | 6.00 |
| Art/Scan4.png | 2172×724 | 6.00 |
| Art/Scan5.png | 1774×887 | 6.00 |
| Art/Scan6.png | 1774×887 | 6.00 |
| Art/Scan8.png | 1774×887 | 6.00 |
| Art/Scan9.png | 1774×887 | 6.00 |
| 合計 | 9枚 | 54.00 |

既存の投影UVが画像寸法に依存するため、リサイズ・圧縮変更はUE画面での前後比較まで保留する。床は728個のコンポーネントから2インスタンスグループへ変更したが、実際の描画コール数とFPSは未測定。

実テスト：Tools/Benchmark.py で720p/1080pを計測。GPUメモリとCPU単体の負荷はUEのプロファイラーで別測定すること。

## 再計測

`python -B Tools/RenderingAudit.py` で9枚の寸法と設定を確認し Saved/GraphicsOffline/Rendering.json を出力する。PNG合計19,446,869バイト、RGBA8換算の基本面56,627,024バイト。幅・高さを1まで半減させる全ミップの仮定では75,469,848バイト。実際のインポート済みuassetとGPU使用量は未確認。

DX11・SM5の現行構成を保つ。Nanite用のターゲット変更は行わず、原画のサイズ・インポート時のnever_streamは維持。現在の材質の共有数は実機の EnvironmentQA/Saved/EnvironmentMaterials.csv で取得する。床は2グループ、案内帯は別のインスタンス。総描画コール数やGPU時間は実機で確認する。

## 2026-12-26 オフライン検査記録

入力ハッシュ `5e8d29eaf19dddf0ea0ee339dd27a79ae97c669c835f2c5767ef90de9ec2f9d5`。対象は OfflineGraphicsLoop.py の source_paths に列挙したテスト用ソース、9枚の原画、基本材質、台帳等。検査開始時と終了時で同一。小容量の一時ディレクトリでは、テストの容量条件を固定し、実際のビルドの5GiB要件は維持した。ファイルの改行コードもハッシュに反映される。

| スイート | 成功 | スキップ |
|---|---:|---:|
| `TestGraphics.py` | 26 | 0 |
| `TestVisualQA.py` | 23 | 0 |
| `TestRelease.py` | 15 | 0 |
| `TestFaceTrack.py` | 10 | 0 |
| `TestOfflineLoop.py` | 15 | 0 |
| `TestMaterials.py` | 12 | 0 |
| `TestScanAudit.py` | 8 | 0 |
| `TestApparelScans.py` | 2 | 0 |
| `TestInterior.py` | 3 | 0 |
| `TestRendering.py` | 3 | 0 |
| `TestBindAudit.py` | 5 | 0 |
| `TestFaceLandmarks.py` | 4 | 0 |
| `TestExpressions.py` | 7 | 0 |
| **合計** | **133** | **0** |

C++17の10本と病棟の配置生成テスト（TestInterior.py 経由）を別途UBSan有効で実行し、全11本で異常終了なし。これらは上記の件数に重複加算していない。UEのコンパイル・ゲーム起動・新規撮影・FPS測定は未実施。

## 首元と旧画面の参照値

- `TestSeam.cpp` で首から肩までの6断面を旧処理と比較。6人物×3制服で5行ごとの半幅の最大変化量は2.984cmから2.365cmに減少。首の接合幅は8.112〜10.475cm。実モデルの動作中の輪郭は未判定。
- `PortraitAudit.py` で左右の端点を同じ順で比較。旧設定と新設定の色差は以下の通り。原画の前面左端と背面右端を一組として、RGBで最も差の大きいチャンネルを記載。原画は変更していない。

| 制服 | 前面左端の差（旧→新） | 前面右端の差（旧→新） |
|---|---:|---:|
| 患者衣 | 7 → 2 | 8 → 1 |
| 看護師 | 18 → 2 | 17 → 2 |
| 白衣 | 6 → 2 | 5 → 2 |

README 掲載の旧PNGはすべて1280×720。画面全体の輝度中央値（8ビット）はPreview 59、Patients 64、Shoulder 81、Battle 96、Curtain 97。UIを含む別構図のため、この値は画質合格のしきい値に使わない。
