# リリース手順チェックリスト（HCBF v0.2.17）

## 1. FSMP（フォーク）— DLL は `hdtSMP64-HCBF` のリポジトリで別に配る
- [ ] `hdtSMP64-HCBF` の `hcbf-integration` を最新（a07d9b2 以降）にして、Release 構成でビルドする。
- [ ] そのコミットで、フォークの Releases にタグ `hcbf-v0.2.17` を作り（公開する。下書きにしない）、`hdtSMP64.dll` を添付する。
  GitHub が自動で付けるソース zip が対応ソースになる。説明には使ったコミットを書き、`LICENSE` / `EXCEPTIONS` も添付すると確実。
- [ ] HCBF の文書（README-INSTALL / RELEASE-NOTES / README）のリンク先がこのリリースページであることを確認する。

## 2. HCBF 本体
- [ ] ソースを新しい作業フォルダに展開し、古い `build` を削除する。
- [ ] `BUILD-HCBF.bat` でビルド（`version.txt` は `v0.2.17`。変えたら再構成が必要）。
- [ ] `package.bat /release` を実行する（診断オフの INI が入る）。
- [ ] できた `HairCollisionBodyFollow-v0.2.17.zip` の中身を確認する。
  - `SKSE\Plugins\HairCollisionBodyFollow.dll` と `.ini`（`Enabled=0` のみ）
  - `Scripts\HCBFNative.pex`、`Scripts\Source\HCBFNative.psc`
  - `README-INSTALL.txt`、`RELEASE-NOTES.md`
  - （FSMP の DLL は入れない。`fsmp\hdtSMP64.dll` を置いた場合だけ `FSMP\` に同梱される）
  - `LICENSE`、`THIRD-PARTY-NOTICES.txt`、`Source\HairCollisionBodyFollow-source\`（HCBF のソース一式）

## 3. 公開前の動作確認（配布 zip を、まっさらな環境に入れて）
- [ ] 古い DLL / INI / PEX を全て削除してから、zip の内容だけを入れる。
- [ ] ログに `connected to FSMP Plugin API 2.1.0` と `FSMP mapping complete` が出る。
- [ ] 体重変化、OBody のプリセット変更、防具の着替えで追従する。
- [ ] `HairCollisionBodyFollow.log` に warning / error が（既知の定型以外）出ない。
- [ ] HCBF を入れずに FSMP だけ入れても動く（HCBF なしで FSMP の追加負荷が無いこと）。

## 4. 公開
- [ ] zip のハッシュを控える: `Get-FileHash .\HairCollisionBodyFollow-v0.2.17.zip -Algorithm SHA256`
- [ ] 配布ページの説明に、`RELEASE-NOTES.md` の要点（必要環境、FSMP の差し替え、既知の制限）を載せる。
- [ ] 配布ページの注意書き: 公式 FSMP や他のフォーク（GPU 版など）とは併用できない。必ず同梱の FSMP を使う。

## 5. 判断が必要な点（私は決められません）
- HCBF 自体のライセンスは GPL-3.0-only にしてあります（`LICENSE`）。著作権表示は `Copyright (C) 2026 waniki239` と仮置きしたので、
  名義や年が違えば `LICENSE` を除くソース先頭の2行、`THIRD-PARTY-NOTICES.txt` を直してください。法的な助言ではありません。
- 公開リポジトリを作る場合は、HCBF のソースも同じ GPL-3.0 で公開するのが最も簡単です（zip 内のソースがあれば必須ではありません）。
- リリースのバージョン表記（`v0.2.17` のまま。変える場合は `version.txt`、CMakeLists.txt、vcpkg.json と各文書を更新）。
