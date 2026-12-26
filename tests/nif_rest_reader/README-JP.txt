NIF 読み取り（nif_rest_reader.inl）のオフライン試験。ゲーム・Python は不要です。
GitHub では、ビルドの前に毎回自動で実行されます（人工の小さな NIF だけを使用）。

1. "x64 Native Tools Command Prompt for VS" を開き、この tests\nif_rest_reader に移動します。
2. build-and-run-test.bat [NIF ファイル（複数指定可）] を実行します。NIF ファイルは無くても構いません。
   例: build-and-run-test.bat "C:\...\meshes\armor\xxx\cuirass_1.nif"
3. 各ファイルについて、頂点数・パーティション数・三角形数が表示され、最後に
   "RESULT: all checks passed" が出れば成功です。3BA を持たないファイルは skipped と出ます。

人工の NIF で確認する内容: 頂点・三角形・形状名・XML のパスが元のデータと一致、範囲外の添字・合わない頂点数や
サイズ・途中で切れたデータの拒否、壊れたデータで落ちないこと。
指定した NIF で確認する内容: 頂点座標が有限で範囲内、三角形の添字が範囲内、ハッシュの一致、途中で切れたファイルの拒否。
