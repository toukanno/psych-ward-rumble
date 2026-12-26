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

入力ハッシュ `4e38c65d7774b52a075946869f16b041e03b039c9525cd44c216aa314345c789`。対象は OfflineGraphicsLoop.py の source_paths に列挙したテスト用ソース、9枚の原画、台帳等。検査開始時と終了時で同一。小容量の一時ディレクトリでは、テストの容量条件を固定し、実際のビルドの5GiB要件は維持した。ファイルの改行コードもハッシュに反映される。

| スイート | 成功 | スキップ |
|---|---:|---:|
| `TestGraphics.py` | 25 | 0 |
| `TestVisualQA.py` | 21 | 0 |
| `TestRelease.py` | 14 | 0 |
| `TestFaceTrack.py` | 10 | 0 |
| `TestOfflineLoop.py` | 11 | 0 |
| `TestMaterials.py` | 6 | 0 |
| `TestScanAudit.py` | 7 | 0 |
| `TestApparelScans.py` | 2 | 0 |
| `TestInterior.py` | 3 | 0 |
| `TestRendering.py` | 3 | 0 |
| `TestBindAudit.py` | 5 | 0 |
| `TestFaceLandmarks.py` | 4 | 0 |
| **合計** | **111** | **0** |

C++17の単体テストのうち、衣服、カメラ、引き戸、表情、頭皮、接合部、揺れ、顔の詳細、姿勢の9本を別途UBSan有効で実行し、異常終了なし。これらは上記の件数に重複加算していない。UEのコンパイル・ゲーム起動・画面検査・FPS測定は未実施。
