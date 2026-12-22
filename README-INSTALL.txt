HairCollisionBodyFollow (HCBF) v0.2.18
=======================================

[English]

WHAT IT DOES
HCBF makes the hair collision proxy meshes of FSMP (HDT-SMP) follow the player's 3BA body shape, so hair
does not clip through a morphed body (RaceMenu / OBody / weight changes / armor body meshes).
Supported collision meshes (exact names): _HP2colWigFull / Mid / Mini, _HP2BcolWigFull / Mid / Mini,
_BDO_colHFullBDO / MidBDO / MiniBDO. Only the player is handled.

REQUIREMENTS
- Skyrim Special Edition with SKSE (developed and tested on Skyrim SE 1.6.1170; other runtimes are untested).
- 3BA body (the body shape must be named "3BA").
- The HCBF-enabled FSMP build (hdtSMP64.dll), downloaded separately from
  https://github.com/waniki239/hdtSMP64-HCBF/releases/tag/v4.1.1-ci-hcbf-0.2.17-44d5340
  (source: https://github.com/waniki239/hdtSMP64-HCBF, branch hcbf-integration; based on FSMP 4.1.1). Official FSMP and other FSMP forks (for example GPU builds) do NOT work:
  they lack the pre-skinning API HCBF needs. Mixing builds can crash the game.
- HCBF and the FSMP build linked above must be installed together (HCBF v0.2.18 uses the same FSMP build as v0.2.17).

INSTALL
1. Delete old files first: WeightBodyVertexProbe.dll / .ini, Scripts\WBVPNative.pex (old name of this mod).
2. Download the zip from the FSMP release linked above. Either install it with your mod manager (FOMOD, pick your CPU variant),
   or take raw-vs2022-windows-avx2\SKSE\Plugins\hdtsmp64.dll (AVX2 suits most CPUs; avx / avx512 / noavx also exist) and
   use it as Data\SKSE\Plugins\hdtSMP64.dll, replacing the old one.
3. Copy this release's SKSE\Plugins\HairCollisionBodyFollow.dll and HairCollisionBodyFollow.ini into Data\SKSE\Plugins.
4. Scripts\HCBFNative.pex is optional (a Papyrus hook some MODs may call); HCBF works without any MOD.
5. Start the game. Log: Documents\My Games\Skyrim Special Edition\SKSE\HairCollisionBodyFollow.log
   ("connected to FSMP Plugin API 2.1.0" or newer and "FSMP mapping complete" mean it works).

UNINSTALL
Delete HairCollisionBodyFollow.dll / .ini and (optional) Scripts\HCBFNative.pex. Restore the official hdtSMP64.dll.

SETTINGS (HairCollisionBodyFollow.ini)
[Diagnostics] Enabled=0   keep 0 for normal play (1 only when asked to collect diagnostics)
[Mapping] RebuildOnWiderRestBody=1, SkipUnchangedWriteback=1   defaults are recommended
[BodyChange] ConfirmWithoutNotify=1   no MOD cooperation required

KNOWN LIMITS
- Changing to a partial body mesh that covers little of the body (for example a cuirass-only mesh) can leave some
  collision points anchored far from the surface; they re-anchor when the full body returns.
- RaceMenu morph editing has not been verified (OBody preset changes, weight changes and armor swaps have).
- Only the player's collision meshes are handled.

OTHER MODS' FILES
HCBF does not modify or include any files from hair MODs. It only adjusts the collision vertices in memory while
the game is running. HCBF is unofficial and not affiliated with the hair MOD authors; please report issues to
https://github.com/waniki239/HairCollisionBodyFollow/issues , not to them.

CREDITS / LICENSE
HCBF is free software under GPL-3.0-only (see LICENSE); its source is in Source\HairCollisionBodyFollow-source.
Third-party notices: THIRD-PARTY-NOTICES.txt.
FSMP (hdtSMP64) by DaymareOn et al. under GPL-3.0 with additional permissions; the modified FSMP source for this
release is at https://github.com/waniki239/hdtSMP64-HCBF (the release page carries the DLL and the matching source).
CommonLibSSE-NG and SKSE are used to build HCBF.

------------------------------------------------------------------------------------------------------------

[日本語]

機能
FSMP（HDT-SMP）の髪のコリジョン用メッシュを、プレイヤーの 3BA ボディ形状に追従させ、
RaceMenu / OBody / 体重変化 / 防具のボディメッシュ変更後も髪が体を貫通しないようにします。
対象のコリジョンメッシュ（完全一致の名前）: _HP2colWigFull / Mid / Mini、_HP2BcolWigFull / Mid / Mini、
_BDO_colHFullBDO / MidBDO / MiniBDO。対象はプレイヤーのみです。

必要なもの
- SKSE 導入済みの Skyrim Special Edition（Skyrim SE 1.6.1170 で開発・確認。他のバージョンは未確認）
- 3BA ボディ（ボディの形状名が「3BA」であること）
- HCBF 対応の FSMP（hdtSMP64.dll）。別途ダウンロードしてください:
  https://github.com/waniki239/hdtSMP64-HCBF/releases/tag/v4.1.1-ci-hcbf-0.2.17-44d5340
  （ソース: https://github.com/waniki239/hdtSMP64-HCBF の hcbf-integration ブランチ。FSMP 4.1.1 ベース）公式の FSMP や、他のフォーク（GPU 版など）では動きません。HCBF が使う
  pre-skinning API が無いためです。組み合わせを間違えるとゲームがクラッシュすることがあります。
- HCBF と、上のリンクの FSMP を必ず一緒に入れてください（HCBF v0.2.18 は v0.2.17 と同じ FSMP を使います）。

導入
1. 古いファイルを削除: WeightBodyVertexProbe.dll / .ini、Scripts\WBVPNative.pex（このMODの旧名称）
2. 上記の FSMP リリースの zip をダウンロードします。MOD マネージャーで入れる（FOMOD で CPU の種別を選ぶ）か、
   zip 内の raw-vs2022-windows-avx2\SKSE\Plugins\hdtsmp64.dll（多くの CPU は AVX2。avx / avx512 / noavx もあります）を
   Data\SKSE\Plugins\hdtSMP64.dll として置き、古いものと置き換えます。
3. このリリースの SKSE\Plugins にある HairCollisionBodyFollow.dll と HairCollisionBodyFollow.ini を Data\SKSE\Plugins へコピーします。
4. Scripts\HCBFNative.pex は任意です（MOD から呼べる Papyrus の関数）。MOD が無くても HCBF は動きます。
5. ゲームを起動します。ログ: Documents\My Games\Skyrim Special Edition\SKSE\HairCollisionBodyFollow.log
   「connected to FSMP Plugin API 2.1.0」（以上）と「FSMP mapping complete」が出ていれば動作しています。

削除
HairCollisionBodyFollow.dll / .ini と（あれば）Scripts\HCBFNative.pex を削除し、公式の hdtSMP64.dll に戻します。

設定（HairCollisionBodyFollow.ini）
[Diagnostics] Enabled=0   通常は 0 のまま（診断を取るときだけ 1）
[Mapping] RebuildOnWiderRestBody=1、SkipUnchangedWriteback=1   既定値を推奨
[BodyChange] ConfirmWithoutNotify=1   MOD の連携は不要

既知の制限
- 体の一部だけを覆うボディメッシュ（胴体だけのキュイラスなど）に切り替わると、一部のコリジョン点が体の面から
  遠くに固定されることがあります。元の全身のメッシュに戻ると、固定し直されます。
- RaceMenu でのモーフ編集は未確認です（OBody のプリセット変更、体重変化、防具の着替えは確認済み）。
- 対象はプレイヤーのコリジョンメッシュだけです。

他の MOD のファイルについて
HCBF は髪型 MOD のファイルを改変せず、同梱もしていません。ゲームの実行中に、メモリ上でコリジョンの頂点位置を
調整するだけです。HCBF は非公式のもので、髪型 MOD の作者とは関係ありません。不具合は髪型 MOD の作者ではなく、
https://github.com/waniki239/HairCollisionBodyFollow/issues へ報告してください。

クレジット / ライセンス
HCBF は GPL-3.0-only のフリーソフトウェアです（LICENSE）。ソースは Source\HairCollisionBodyFollow-source にあります。
第三者の表記は THIRD-PARTY-NOTICES.txt にあります。
FSMP（hdtSMP64）は DaymareOn らによるもので、GPL-3.0（追加許諾あり）です。このリリース用に改変した FSMP の
ソースは https://github.com/waniki239/hdtSMP64-HCBF にあります（リリースページに DLL と対応ソースがあります）。HCBF のビルドには CommonLibSSE-NG と SKSE を使用しています。
