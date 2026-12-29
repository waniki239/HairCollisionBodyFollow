HairCollisionBodyFollow (HCBF) v0.7.0
======================================

[English]

WHAT IT DOES
HCBF makes the hair collision proxy meshes of FSMP (HDT-SMP) follow the 3BA body shape of the player and of
followers, so hair does not clip through a morphed body (RaceMenu / OBody / weight changes / armor body meshes).
Works with SMP hair chosen in RaceMenu and with SMP wigs (equipment) that have their own body collision mesh;
the mesh is found automatically. Wigs were checked with KS Hairdos SMP.
Checked with Hair Pack 02 / BDO, KS Hairdos SMP, the Xing / Dint999 / Fuse00 hair pack and
Koralina's hair.
Followers: female teammates near the player are handled too, with SMP wigs or with SMP hair baked into their face file.
Other NPCs are not touched.

REQUIREMENTS
- Skyrim SE / AE with SKSE and Address Library (developed and tested on 1.6.1170; a user reported that it runs on
  1.5.97; other SE / AE versions should work but are untested; VR is not supported).
- 3BA body (the body shape must be named "3BA").
  Experimental, not tested in game by the author: BHUNP (body shape named "BaseShape"). Turn it off with BHUNP=0 under [Body] in the INI.
  Experimental: UBE 2.0 (same shape name; tested in game with two hairs and one outfit). BHUNP=0 turns it off too.
  Experimental: GT SOFTBODY (body shape named "Softbody" or "GTC"). The hair collides with the current body shape; jiggle and
  dents of the soft body are not followed.
- Official FSMP 4.1.1 with its Scripts folder (tested). No modified FSMP is needed.
- Best results: build the hair's collision mesh and the body in BodySlide with the same preset (zeroed sliders for
  OBody). A mesh built for another shape is fitted automatically.

INSTALL
1. Install this ZIP with your mod manager, or copy its SKSE and Scripts folders into Data.
2. Upgrading from HCBF v0.2.x: reinstall official FSMP in place of the HCBF build of FSMP (hdtSMP64.dll).
   Upgrading from WeightBodyVertexProbe: delete WeightBodyVertexProbe.dll / .ini and Scripts\WBVPNative.pex.
   If you renamed the DLL to make it work on Skyrim 1.5.97 (zzz_HairCollisionBodyFollow.dll), delete the renamed file.
3. Start the game. Log: Documents\My Games\Skyrim Special Edition\SKSE\HairCollisionBodyFollow.log
   Search it for [HCBF][STATUS]: one line says whether HCBF works, or why not.
   ("connected to FSMP Plugin API" and "physics rebuild requested" mean it works).
Scripts\HCBFNative.pex is optional (a Papyrus hook some MODs may call); HCBF works without any MOD.

UNINSTALL
Delete HairCollisionBodyFollow.dll / .ini and (optional) Scripts\HCBFNative.pex.

SETTINGS (HairCollisionBodyFollow.ini)
[Diagnostics] Enabled=0   keep 0 for normal play (1 only when asked to collect diagnostics)
[Mapping] RebuildOnWiderRestBody=1   default is recommended
[BodyChange] ConfirmWithoutNotify=1   no MOD cooperation required
[Hair] AutoDetect=1, Include=, Exclude=   the collision mesh is found automatically; names can be added or excluded
[Hair] Wigs=1   0 = only the hair chosen in RaceMenu
[Hair] FitToBody=1   0 = keep a collision mesh that was made larger on purpose (e.g. for thick outfits)
[Body] Shapes=          further body shape names, separated by commas, for a body or outfit that is based on a supported body
                        but names it differently. [HCBF][BODY] in the log shows the name.
[Followers] Enabled=1   0 = only the player
[Followers] Max=4   how many followers are handled at once (0-20)
[FSMP] RebuildDelayMs=400   how long (ms) the body must stay unchanged before the physics is rebuilt

KNOWN LIMITS
- Each body change rebuilds that character's SMP physics once, one character at a time. Depending on your setup this can be a brief hitch.
- The hair collision follows about one second after the body change.
- FSMP 4.1.1 rebuilds only the first skeleton it finds for the player. If that is the first-person skeleton, HCBF
  runs "smp reset" instead, which resets the SMP physics of everybody nearby once.
- Changing to a partial body mesh that covers little of the body (for example a cuirass-only mesh) can leave some
  collision points anchored far from the surface; they re-anchor when the full body returns.
- Body edits made inside RaceMenu have not been verified (hair changes there, OBody presets, weight changes and
  armor swaps have).
- Followers count when the game marks them as the player's teammate. Followers with their own framework may not be.
- Followers with a custom body may not work: the body must be based on 3BA and its shape must be named "3BA" (BHUNP and UBE: "BaseShape", GT SOFTBODY: "Softbody" or "GTC"), with or without a number at the end, or be listed in [Body] Shapes.
- Hair baked into an NPC's face file may not follow poses such as sitting or bending.
- If DCMF also morphs the same hair collision, use only one of them (DCMF's SMP patch off, or Exclude= in HCBF).

OTHER MODS' FILES
HCBF does not modify or include any files from hair MODs. It only adjusts the collision vertices in memory while
the game is running. HCBF is unofficial and not affiliated with the hair MOD authors; please report issues to
https://github.com/waniki239/HairCollisionBodyFollow/issues , not to them.

CREDITS / LICENSE
HCBF is free software under GPL-3.0-only (see LICENSE); source: https://github.com/waniki239/HairCollisionBodyFollow
(the exact commit is in SOURCE.txt).
Third-party notices: THIRD-PARTY-NOTICES.txt.
FSMP (hdtSMP64) by DaymareOn et al. is required but not included. CommonLibSSE-NG and SKSE are used to build HCBF.

------------------------------------------------------------------------------------------------------------

[日本語]

機能
FSMP（HDT-SMP）の髪のコリジョン用メッシュを、プレイヤーとフォロワーの 3BA ボディ形状に追従させ、
RaceMenu / OBody / 体重変化 / 防具のボディメッシュ変更後も髪が体を貫通しないようにします。
RaceMenu で選んだ SMP 髪と SMP ウィッグ（装備品）のうち、体用のコリジョンを持つものに対応します。
コリジョンは自動で見つけます。ウィッグは KS Hairdos SMP で確認しました。
確認済み: Hair Pack 02 / BDO、KS Hairdos SMP、Xing / Dint999 / Fuse00 の詰め合わせ、Koralina の髪。
フォロワー: 近くにいる仲間の女性フォロワーにも対応します。SMP ウィッグの人と、SMP 髪が顔ファイルに焼き込まれた人が対象です。
仲間でない NPC には何もしません。

必要なもの
- SKSE と Address Library を導入済みの Skyrim SE / AE（1.6.1170 で開発・確認。1.5.97 は利用者から動作報告あり。
  他の SE / AE は動く見込みですが未確認。
  VR は非対応）
- 3BA ボディ（ボディの形状名が「3BA」であること）
  BHUNP（形状名「BaseShape」）にも試験的に対応（作者はゲーム内で未確認）。INI の [Body] で BHUNP=0 にすると無効になります。
  UBE 2.0（形状名は BHUNP と同じ）にも試験的に対応。ゲーム内で髪2つと服1着で確認しました。BHUNP=0 にすると、こちらも無効になります。
  GT SOFTBODY（形状名「Softbody」か「GTC」）にも試験的に対応。髪は今の体形に当たりますが、揺れやへこみには追従しません。
- 公式の FSMP 4.1.1（確認済み。Scripts フォルダも必要）。改造版の FSMP は不要です。
- 髪のコリジョンと体は、BodySlide で同じプリセットで作るのが理想です（OBody を使う場合はゼロスライダー）。
  違う体型で作ったコリジョンは、自動で体に合わせます。

導入
1. この zip を MOD マネージャーで入れるか、中の SKSE と Scripts フォルダを Data へコピーします。
2. HCBF v0.2.x から更新する場合: HCBF 用の FSMP（hdtSMP64.dll）を、公式の FSMP に戻します。
   WeightBodyVertexProbe から更新する場合: WeightBodyVertexProbe.dll / .ini と Scripts\WBVPNative.pex を削除します。
   Skyrim 1.5.97 で動かすために DLL の名前を変えていた場合（zzz_HairCollisionBodyFollow.dll など）: 名前を変えたファイルを削除します。
3. ゲームを起動します。ログ: Documents\My Games\Skyrim Special Edition\SKSE\HairCollisionBodyFollow.log
   [HCBF][STATUS] で検索すると、動いているか、動かない理由が 1 行で分かります（英語）。
   「connected to FSMP Plugin API」と「physics rebuild requested」が出ていれば動作しています。
Scripts\HCBFNative.pex は任意です（MOD から呼べる Papyrus の関数）。MOD が無くても HCBF は動きます。

削除
HairCollisionBodyFollow.dll / .ini と（あれば）Scripts\HCBFNative.pex を削除します。

設定（HairCollisionBodyFollow.ini）
[Diagnostics] Enabled=0   通常は 0 のまま（診断を取るときだけ 1）
[Mapping] RebuildOnWiderRestBody=1   既定値を推奨
[BodyChange] ConfirmWithoutNotify=1   MOD の連携は不要
[Hair] AutoDetect=1、Include=、Exclude=   コリジョンは自動で見つけます。形状名の追加と除外もできます
[Hair] Wigs=1   0 = RaceMenu で選んだ髪だけを対象にする
[Hair] FitToBody=1   0 = 厚い衣装用などにわざと大きく作ったコリジョンを、そのまま使う
[Body] Shapes=          対応する体を元にしていて、形状名だけが違う体や防具の名前（カンマ区切り）。名前はログの [HCBF][BODY] で分かります。
[Followers] Enabled=1   0 = プレイヤーだけを対象にする
[Followers] Max=4   同時に対応するフォロワーの人数（0〜20）
[FSMP] RebuildDelayMs=400   体型の変化が落ち着いてから物理を作り直すまでの時間（ミリ秒）

既知の制限
- 体型が変わるたびに、そのキャラクターの SMP の物理を 1 回作り直します（1 人ずつ）。環境によっては一瞬引っかかることがあります。
- 髪のコリジョンは、体型の変化から 1 秒ほど遅れて追従します。
- FSMP 4.1.1 は、プレイヤーの骨格のうち最初に見つけた 1 つだけを作り直します。それが一人称用だった場合は、
  HCBF が代わりに smp reset を実行します（近くの全員の SMP の物理が 1 回リセットされます）。
- 体の一部だけを覆うボディメッシュ（胴体だけのキュイラスなど）に切り替わると、一部のコリジョン点が体の面から
  遠くに固定されることがあります。元の全身のメッシュに戻ると、固定し直されます。
- RaceMenu での体型の編集は未確認です（RaceMenu での髪型変更、OBody のプリセット変更、体重変化、防具の着替えは確認済み）。
- フォロワーは、ゲームが「プレイヤーの仲間」と扱っている人が対象です。独自の仕組みを持つフォロワーは対象にならない場合があります。
- 専用ボディ（カスタムボディ）のフォロワーでは動かない場合があります。3BA を元にした体で、形状名が「3BA」のまま（BHUNP と UBE は「BaseShape」、GT SOFTBODY は「Softbody」か「GTC」。後ろに数字が付いていても可）であるか、[Body] Shapes に書いてある必要があります。
- 顔ファイルに焼き込まれた髪は、座る・かがむなどのポーズに追従しない場合があります。
- DCMF も同じ髪のコリジョンを変形する場合は、どちらか一方だけを使ってください（DCMF の SMP パッチを切るか、HCBF の
  Exclude= に形状名を書く）。

他の MOD のファイルについて
HCBF は髪型 MOD のファイルを改変せず、同梱もしていません。ゲームの実行中に、メモリ上でコリジョンの頂点位置を
調整するだけです。HCBF は非公式のもので、髪型 MOD の作者とは関係ありません。不具合は髪型 MOD の作者ではなく、
https://github.com/waniki239/HairCollisionBodyFollow/issues へ報告してください。

クレジット / ライセンス
HCBF は GPL-3.0-only のフリーソフトウェアです（LICENSE）。ソース: https://github.com/waniki239/HairCollisionBodyFollow
（この版のコミットは SOURCE.txt に書いてあります）。
第三者の表記は THIRD-PARTY-NOTICES.txt にあります。
FSMP（hdtSMP64、DaymareOn ら）は必要ですが、同梱していません。HCBF のビルドには CommonLibSSE-NG と SKSE を使用しています。
