Scriptname OFootBlockAPI Hidden

; Native bridge between the OFootBlock MCM script and the SKSE plugin.
; Key codes follow SkyUI's keymap convention: keyboard DXScanCode (0-255), mouse 256 + button index.

Int Function GetHotkeyKey1() native global
Int Function GetHotkeyKey2() native global
Bool Function SetHotkeyKey1(Int a_keyCode) native global
Bool Function SetHotkeyKey2(Int a_keyCode) native global

; 0 = Player only, 1 = All OStim scene actors
Int Function GetFreezeTarget() native global
Bool Function SetFreezeTarget(Int a_target) native global

; 1 = Feet, 2 = Toes, 3 = Feet and toes
Int Function GetFreezeBones() native global
Bool Function SetFreezeBones(Int a_bones) native global

; Looks up a translated string from Interface/Translations/OFootBlock_<LANGUAGE>.txt (e.g. OFootBlock_ENGLISH.txt).
; Returns a_fallback when the file or key does not exist.
String Function GetLocalizedText(String a_key, String a_fallback) native global
