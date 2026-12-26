# リリース手順チェックリスト（HCBF v0.6.1）

## 1. パッケージを作る
- [ ] `version.txt` を `v0.6.1` にする（CMakeLists.txt と vcpkg.json は `0.6.1`）。
- [ ] `feature/**` か `ci/**` ブランチへ push し、Actions の成果物（Artifacts）の zip を使う（`Enabled=0` でなければ止まる）。
- [ ] zip の中身を確認する。
  - `SKSE\Plugins\HairCollisionBodyFollow.dll` と `.ini`
  - `Scripts\HCBFNative.pex`、`Scripts\Source\HCBFNative.psc`
  - `README-INSTALL.txt`、`RELEASE-NOTES.md`、`LICENSE`、`THIRD-PARTY-NOTICES.txt`、`SOURCE.txt`（ソースのコミットへのリンク）

## 2. 動作確認（公式 FSMP 4.1.1）
- [ ] ログに `connected to FSMP Plugin API 2.0.0` と `physics rebuild requested` が出る。error が出ない。
- [ ] 体型の変化、防具の着替え、RaceMenu での髪型変更、ロードの後に髪が追従する。
- [ ] ログの `[HCBF][DETECT]` で、体用のコリジョンだけが `followed` になっている。
- [ ] ウィッグの着け外しと、着けたままの体型変化に追従する。
- [ ] 仲間のフォロワー（ウィッグ型と顔ファイル型）の体型変化と着替えに追従する。2 人以上でも動く。
- [ ] 兜やフードを着け外ししても、おかしくならない。
- [ ] 顔ファイル型の髪で `uses its own coordinates` が出て、`mapping complete` の median がほぼ 0 になっている。
- [ ] 一人称で体型を変え、三人称に戻しても追従している。

## 3. 公開
- [ ] GitHub の Releases でタグ `v0.6.1` を `main` に付け、zip を添付し、`RELEASE-NOTES.md` を説明に貼る。
