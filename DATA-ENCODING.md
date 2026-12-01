# Data file encoding in this repository

The large files under `data/` are stored as **gzip + base64** text
(`<name>.gz.b64`) because the upload channel used to publish this
repository rejects multi-megabyte request bodies. The content is
byte-identical to the original files after decoding:

```sh
base64 -d data/exact1e10_e2_s0.tsv.gz.b64 | gunzip > data/exact1e10_e2_s0.tsv
```

The SHA-256 of every decoded file matches the corresponding entry in
`MANIFEST.sha256` in this repository, so integrity is verifiable
end-to-end.

Encoded files: exact1e10_e1_s0.tsv, exact1e10_e1_s1.tsv,
exact1e10_e2_s0.tsv, exact1e10_e2_s1.tsv, exact2e9_e1_s0.tsv,
exact2e9_e1_s1.tsv, exact2e9_e2_s0.tsv, exact2e9_e2_s1.tsv,
cand_1e10.txt, cand_1e10_s0.txt, cand_1e10_s1.txt,
cand_1e10_s1_e2.txt, cand_2e9.txt (each stored with the suffix
`.gz.b64` under `data/`). All smaller files are stored verbatim.
