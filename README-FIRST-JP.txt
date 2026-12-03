HCBF v0.2.17 Beta 4 (stage3a-diag13 / HairCollisionBodyFollow（旧 WeightBodyVertexProbe）)

【現在の動作（最初に読んでください）】
- 体重変化MODなどからの通知は不要です。HCBFがBodyの変化を自分で検知します。
- 初期Bodyは、着用中の防具NIFから読んだ「未変形の休止形状」が検証できた時点で確定します
  （[BodyChange] ConfirmWithoutNotify=1、既定）。
- 検知はFSMPのイベント駆動です。HCBF独自のタイマーや常時ポーリングはありません。
  確定後は250ms間隔（確定前は1秒間隔）でスキン/パーティションのポインタを比べ、変化があれば再検査します。
- コリジョン頂点の書き込みは「現在のBody表面の点＋保存済みオフセット」です。
  FSMPが前回の値を保持している間は書き込みを省略します（[Mapping] SkipUnchangedWriteback=1、既定）。
  実測の合計負荷は1秒あたり0.2〜0.4ms程度です。
- HCBFNative.NotifyBodyUpdated() は互換用のオプションとして残してあります。呼ぶと即時に更新を依頼しますが、必須ではありません。
- 未確認: RaceMenu / OBody で変えた体型への追従。バッファがポインタ変更なしに書き換えられる場合は検知できない可能性があります。
  [BodyChange] ProbeIntervalMs（診断のみ・ログのみ）で確認できます。

【設定ファイル HairCollisionBodyFollow.ini】
[Diagnostics] Enabled   : 既定は0（診断なし）。1にしてゲームを再起動すると、詳細CSVの出力と診断ログが有効になります。
[Mapping] RebuildOnWiderRestBody : 幅の広い休止形状のBodyが現れたとき、マッピングを作り直す。
[Mapping] SkipUnchangedWriteback : 変化がないときの書き込み省略。
[BodyChange] ProbeIntervalMs     : 診断用プローブの間隔(ms)。0で無効。
[BodyChange] ConfirmWithoutNotify: 通知なしで初期Bodyを確定する。0なら通知を待つ（従来動作）。
未知のキーはログに「config: unknown key ... ignored」と1回出ます。
旧版の ApplyProbeChanges / IgnoreNotify は廃止しました。古いINIに残っていたら削除してください。

【バージョン表記】
- version.txt が正式な表記です。ログの「[HCBF] build tag:」はCMakeがversion.txtから生成するので、必ず一致します。
- CMakeLists.txt と vcpkg.json は数値部分の 0.2.17 を保持しています（プレリリース文字列を持てないため）。

【展開先】
このZIPの最上位フォルダを、既存の CommonLibSSE-NG-install フォルダと並ぶ作業ルートに展開してください。
既存の CommonLibSSE-NG-install は削除・上書き・再ビルドしないでください。

【ビルド】
1. Visual Studio の x64 Native Tools Command Prompt を開く
2. set "VCPKG_ROOT=C:\vcpkg"（実際の配置先に合わせる）
3. cd /d <HCBF作業ルート>\<このフォルダ>
4. BUILD-HCBF.bat
5. 成功後 package.bat（配布用は package.bat /release）
※ CMakeがversion.txtを読むので、version.txtを書き換えたら再構成（BUILD-HCBF.bat）が必要です。

【FSMP側】
waniki239/hdtSMP64-HCBF の hcbf-integration ブランチ（Plugin API 2.1.0）をビルドして使ってください。診断CSVが必要なときだけ hcbf-diagnostics ブランチ（API 2.2.0）に差し替えます。fsmp-patch は廃止しました。

【注意】
Windows/MSVCでのビルドは未実施です。ビルドエラーがあればログを送ってください。

【名称変更（diag13）】
- 旧 WeightBodyVertexProbe（WBVP）→ HairCollisionBodyFollow（HCBF）。
- DLL: HairCollisionBodyFollow.dll / ini: HairCollisionBodyFollow.ini / ログ: HairCollisionBodyFollow.log
- Papyrus: HCBFNative（旧 WBVPNative）。関数名 NotifyBodyUpdated は同じです。
- ログの接頭辞は [HCBF]、診断CSVの接頭辞は HCBF_ です。
- 旧ファイル（WeightBodyVertexProbe.dll / .ini / .log、Scripts の WBVPNative.pex）は、削除してください。
  旧DLLが残ると、新旧のDLLが両方読み込まれます。
- 旧iniの設定は引き継がれません。新しいiniが初回起動で作られます。
- FSMPフォークは waniki239/hdtSMP64-HCBF（旧 hdtSMP64-WBVP）に改名しました。FSMP 4.1.1（上流コミット 2215ec3）ベースです。旧ブランチ wbvp-integration 等は archive/ タグに保存してあります。
