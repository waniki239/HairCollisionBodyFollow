# v98 — v0.2.17-beta4-stage3a-diag12-package-bat-fix

- Fixed `package.bat` (broken in diag11): the new INFO message inside the `if ... ( ... ) else if ... ( ... )`
  block contained a closing parenthesis, which ended the block early and made cmd stop with
  "'.' の使い方が誤っています" right after the `[INFO] DLL:` line. The message no longer contains parentheses.
- No plugin code changed since diag11.
