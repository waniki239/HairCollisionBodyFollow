Scriptname HCBFNative Hidden

; Notify HCBF that the weight-change MOD has finished updating the player's Body.
; HCBF refreshes the selected Body on an SKSE UI task. No periodic polling is used.
Function NotifyBodyUpdated() Global Native
