# v90 — v0.2.17-beta4-stage3a-diag4

- ini の [Diagnostics]/[Mapping]/[BodyChange] 内の認識できないキーを、ログに WARN 1行で出す
  (例: `[WBVP] config: unknown key 'ConfirmWithoutNotif' in [BodyChange] ignored`)。候補提案はしない。
- 動作の変更はそれ以外なし。`[Diagnostics] Enabled=1` の既定は維持。
