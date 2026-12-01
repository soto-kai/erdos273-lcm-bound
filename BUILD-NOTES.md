# BUILD-NOTES — 公開パッケージ作成記録

## 監査の再実行（パッケージ作成の前提）
- 日時：2026-12-01 13:24:01–13:24:07 UTC
- 実行場所：`~/workspace/erdos273/claude-r3/` で `./audit_1e10.sh` を無改変のまま実行
- 結果：**AUDIT PASS、exit code 0**
  - shard partition: OK
  - 篩 K=200 vs K=100：バイト単位一致
  - 候補 502,872 件（distinct 502,872、sha256 `3cb121f4…a3033c1`）
  - E1：judged=502,872、missing=0、extra=0、conflicts=0、全件 NO_COVERING（総ノード 12,373,702、max 2,548,883 @ L=8,821,612,800）
  - E2：judged=502,872、missing=0、extra=0、conflicts=0、全件 NO_COVERING（総ノード 26,658,693、max 6,390,673 @ L=8,821,612,800）
- 全出力は `AUDIT-OUTPUT.txt` に保存済み。

## コピー元と内容
すべてコピー（移動ではない）。元のワークスペースは無変更。

### code/（元：`~/workspace/erdos273/claude-r3/`）
- `qdfs.cpp` — E1 本体（エンジン名 `qdfs_cpp_stab_eo`）
- `qdfs_indep_eo.cpp` — E2 本体（エンジン名 `qdfs_indep_eo_stab`）
- `qdfs_indep_eo_split.cpp` — E2 分割版（hard 2 件の判定に使用、エンジン名 `qdfs_indep_eo_stab_split`）
- `cand_sieve.cpp` / `cand_sieve_v2.cpp` — 候補篩（K=200 / K=100 の二重生成用）
- `run_qdfs_chunked.py` — バッチランナー
- `run_split.py` / `validate_split.py` — 分割ランナーとその等価性検証
- `audit_window.py` / `audit_1e10.sh` — 監査

### data/（元：`~/workspace/erdos273/claude-r3/data/`）
- 候補リスト：`cand_2e9.txt`（100,327 件）、`cand_1e10.txt`（502,872 件）、シャード類（`cand_1e10_s0/s1/s1_e2`、`cand_1e10_hard/hard2`）
- 判定ファイル：`exact2e9_{e1,e2}_s{0,1}.tsv`、`exact1e10_{e1,e2}_s{0,1}.tsv`、`exact1e10_e2_hard.tsv`、`exact1e10_e2_hard2.tsv`
- `split_8821612800_summary.txt` — 最難ケース L=8,821,612,800 の分割ログ要約（今回生成）

### verification/
- `INDEPENDENT-SAT-CROSSCHECK.md` — 元：`~/workspace/erdos273/independent-check/REPORT.md` のコピー（改名のみ）

## 除外したものと理由
- `cand_1e10_K100.txt`（5,531,592 B）：`cand_1e10.txt` とバイト単位で同一（sha256 一致を README に記載）
- `cand_1e10_stats.tsv` / `cand_1e10_K100_stats.tsv`（各 17,573,909 B、互いに同一）：篩の統計ファイル。判定には不要なため除外し、sha256 を README に記載。なお `audit_1e10.sh` の篩バイト比較ステップはこの 2 ファイル（と K100 候補ファイル）を元のワークスペースから参照する。パッケージ単体で再実行できるのは中核の `audit_window.py` チェックまで（README に明記）。
- `cand_2e9_K50.txt`（`cand_2e9.txt` と同一）、`cand_2e9_stats.tsv` / `cand_2e9_K50_stats.tsv`、`cand_2e9_s0/s1.txt`：同上（ハッシュは README 記載）
- `data/split/*.log`（8821612800: 958,362 B / 8454045600: 54,937 B）：中間ログ全量は含めず、要約ファイルで代替
- `qdfs2.cpp` / `qdfs3.cpp` / `qrel.cpp` / `qdfs_thr.cpp` 等：健全性未確認で主張に未使用（試行ログに明記）のため除外
- `qtob273.py` 等の QTOB 系：今回の主張（lcm ≥ 10¹⁰）には未使用のため除外
- コンパイル済みバイナリ：ソースから再構築可能なため除外（ビルド手順は README 記載）

## 注意点
- このパッケージは、所有者の承認を得て 2026-12-01 に GitHub の公開リポジトリ https://github.com/soto-kai/erdos273-lcm-bound へ公開した（大容量ファイルは送信経路の上限のため gzip+base64 形式、復号手順はリポジトリの DATA-ENCODING.md）。erdosproblems.com への更新連絡と arXiv 投稿は未実施。
- 主張の留保（計算機証明であり形式検証ではない、E1/E2 は商トーラス還元という同じ数学的枠組みを共有、SAT 独立検証は窓規模に到達していない）は README の Caveats 節に明記済み。
- `MANIFEST.sha256` はパッケージ内全ファイル（MANIFEST 自体を除く）の sha256。なお GitHub リポジトリには、パッケージ外の案内ファイル DATA-ENCODING.md が追加されており、同ファイルはマニフェストの対象外。
