NIF 読み取り（nif_rest_reader.inl）のオフライン試験。ゲーム・Python は不要です。

1. "x64 Native Tools Command Prompt for VS" を開き、この tests\nif_rest_reader に移動します。
2. build-and-run-test.bat <NIF ファイル> [複数指定可] を実行します。
   例: build-and-run-test.bat "C:\...\meshes\armor\xxx\cuirass_1.nif"
3. 各ファイルについて、頂点数・パーティション数・既知頂点数が表示され、最後に
   "RESULT: all checks passed" が出れば成功です。3BA を持たないファイルは skipped と出ます。

確認する内容: 頂点座標が有限で範囲内、三角形の添字が範囲内、ハッシュの一致、
複数パーティションでの既知頂点が 9 割以上、途中で切れたファイルの拒否、壊れたヘッダーで落ちないこと。
