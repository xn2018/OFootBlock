Scriptname OFootBlockMCM extends SKI_ConfigBase

; All visible MCM text is filled from variables. Defaults are English; every string is overridden from
; Data/Interface/Translations/OFootBlock_<LANGUAGE>.txt (falling back to OFootBlock_ENGLISH.txt)
; through OFootBlockAPI.GetLocalizedText(key, defaultText).

String _sModName = "OFootBlock"
String _sPageSettings = "Settings"

String _sHeaderHotkeys = "Hotkeys"
String _sKey1 = "Combo Key 1"
String _sKey2 = "Combo Key 2"

String _sHeaderFreeze = "Freeze"
String _sFreezeTarget = "Freeze Target"
String _sFreezeTargetPlayerOnly = "Player only"
String _sFreezeTargetAllSceneActors = "All scene actors"
String _sFreezeBones = "Freeze Bones"
String _sBonesFeet = "Feet"
String _sBonesToes = "Toes"
String _sBonesBoth = "Feet and toes"

String _sInfoHotkeys = "Hold both keys at the same time to toggle foot freeze (default: Shift + F6)."
String _sInfoFreezeTarget = "Player only: freezes only the female player's feet. All scene actors: freezes the feet of every female actor in the OStim scene. Male actors are never frozen."
String _sInfoFreezeBones = "Choose which bones to freeze: feet, toes, or both."

String _sNotifyKey1Invalid = "OFootBlock: Invalid key, or the same as Combo Key 2."
String _sNotifyKey2Invalid = "OFootBlock: Invalid key, or the same as Combo Key 1."

Int _key1 = 42
Int _key2 = 64
Int _freezeTarget = 1
Int _freezeBones = 3

Int _oidKey1 = -1
Int _oidKey2 = -1
Int _oidTarget = -1
Int _oidBones = -1

String[] _targetOptions
String[] _bonesOptions

Event OnConfigInit()
	LoadLocalization()
	ModName = _sModName
	Pages = new String[1]
	Pages[0] = _sPageSettings
	LoadFromPlugin()
EndEvent

Int Function GetVersion()
	Return 1
EndFunction

Event OnConfigOpen()
	LoadLocalization()
	LoadFromPlugin()
EndEvent

Function LoadLocalization()
	_sModName = OFootBlockAPI.GetLocalizedText("ModName", _sModName)
	_sPageSettings = OFootBlockAPI.GetLocalizedText("PageSettings", _sPageSettings)

	_sHeaderHotkeys = OFootBlockAPI.GetLocalizedText("HeaderHotkeys", _sHeaderHotkeys)
	_sKey1 = OFootBlockAPI.GetLocalizedText("Key1", _sKey1)
	_sKey2 = OFootBlockAPI.GetLocalizedText("Key2", _sKey2)

	_sHeaderFreeze = OFootBlockAPI.GetLocalizedText("HeaderFreeze", _sHeaderFreeze)
	_sFreezeTarget = OFootBlockAPI.GetLocalizedText("FreezeTarget", _sFreezeTarget)
	_sFreezeTargetPlayerOnly = OFootBlockAPI.GetLocalizedText("FreezeTargetPlayerOnly", _sFreezeTargetPlayerOnly)
	_sFreezeTargetAllSceneActors = OFootBlockAPI.GetLocalizedText("FreezeTargetAllSceneActors", _sFreezeTargetAllSceneActors)
	_sFreezeBones = OFootBlockAPI.GetLocalizedText("FreezeBones", _sFreezeBones)
	_sBonesFeet = OFootBlockAPI.GetLocalizedText("FreezeBonesFeet", _sBonesFeet)
	_sBonesToes = OFootBlockAPI.GetLocalizedText("FreezeBonesToes", _sBonesToes)
	_sBonesBoth = OFootBlockAPI.GetLocalizedText("FreezeBonesBoth", _sBonesBoth)

	_sInfoHotkeys = OFootBlockAPI.GetLocalizedText("InfoHotkeys", _sInfoHotkeys)
	_sInfoFreezeTarget = OFootBlockAPI.GetLocalizedText("InfoFreezeTarget", _sInfoFreezeTarget)
	_sInfoFreezeBones = OFootBlockAPI.GetLocalizedText("InfoFreezeBones", _sInfoFreezeBones)

	_sNotifyKey1Invalid = OFootBlockAPI.GetLocalizedText("NotifyKey1Invalid", _sNotifyKey1Invalid)
	_sNotifyKey2Invalid = OFootBlockAPI.GetLocalizedText("NotifyKey2Invalid", _sNotifyKey2Invalid)

	_targetOptions = new String[2]
	_targetOptions[0] = _sFreezeTargetPlayerOnly
	_targetOptions[1] = _sFreezeTargetAllSceneActors

	_bonesOptions = new String[3]
	_bonesOptions[0] = _sBonesFeet
	_bonesOptions[1] = _sBonesToes
	_bonesOptions[2] = _sBonesBoth
EndFunction

Function LoadFromPlugin()
	_key1 = OFootBlockAPI.GetHotkeyKey1()
	_key2 = OFootBlockAPI.GetHotkeyKey2()
	_freezeTarget = OFootBlockAPI.GetFreezeTarget()
	_freezeBones = OFootBlockAPI.GetFreezeBones()
EndFunction

; Menu index (0 = feet, 1 = toes, 2 = both) <-> bone bit mask (1, 2, 3)
Int Function MaskFromIndex(Int a_index)
	If a_index == 0
		Return 1
	ElseIf a_index == 1
		Return 2
	EndIf
	Return 3
EndFunction

Int Function IndexFromMask(Int a_mask)
	If a_mask == 1
		Return 0
	ElseIf a_mask == 2
		Return 1
	EndIf
	Return 2
EndFunction

Event OnPageReset(String a_page)
	SetCursorFillMode(TOP_TO_BOTTOM)

	AddHeaderOption(_sHeaderHotkeys)
	_oidKey1 = AddKeyMapOption(_sKey1, _key1)
	_oidKey2 = AddKeyMapOption(_sKey2, _key2)
	AddEmptyOption()
	AddEmptyOption()

	AddHeaderOption(_sHeaderFreeze)
	_oidTarget = AddMenuOption(_sFreezeTarget, _targetOptions[_freezeTarget])
	_oidBones = AddMenuOption(_sFreezeBones, _bonesOptions[IndexFromMask(_freezeBones)])
EndEvent

Event OnOptionHighlight(Int a_option)
	If a_option == _oidKey1 || a_option == _oidKey2
		SetInfoText(_sInfoHotkeys)
	ElseIf a_option == _oidTarget
		SetInfoText(_sInfoFreezeTarget)
	ElseIf a_option == _oidBones
		SetInfoText(_sInfoFreezeBones)
	EndIf
EndEvent

Event OnOptionDefault(Int a_option)
	If a_option == _oidKey1
		If OFootBlockAPI.SetHotkeyKey1(42)
			_key1 = 42
		EndIf
		SetKeyMapOptionValue(_oidKey1, _key1)
	ElseIf a_option == _oidKey2
		If OFootBlockAPI.SetHotkeyKey2(64)
			_key2 = 64
		EndIf
		SetKeyMapOptionValue(_oidKey2, _key2)
	ElseIf a_option == _oidTarget
		If OFootBlockAPI.SetFreezeTarget(1)
			_freezeTarget = 1
		EndIf
		SetMenuOptionValue(_oidTarget, _targetOptions[_freezeTarget])
	ElseIf a_option == _oidBones
		If OFootBlockAPI.SetFreezeBones(3)
			_freezeBones = 3
		EndIf
		SetMenuOptionValue(_oidBones, _bonesOptions[IndexFromMask(_freezeBones)])
	EndIf
EndEvent

Event OnOptionKeyMapChange(Int a_option, Int a_keyCode, String a_conflictControl, String a_conflictName)
	If a_option == _oidKey1
		If OFootBlockAPI.SetHotkeyKey1(a_keyCode)
			_key1 = a_keyCode
		Else
			Debug.Notification(_sNotifyKey1Invalid)
		EndIf
		SetKeyMapOptionValue(_oidKey1, _key1)
	ElseIf a_option == _oidKey2
		If OFootBlockAPI.SetHotkeyKey2(a_keyCode)
			_key2 = a_keyCode
		Else
			Debug.Notification(_sNotifyKey2Invalid)
		EndIf
		SetKeyMapOptionValue(_oidKey2, _key2)
	EndIf
EndEvent

Event OnOptionMenuOpen(Int a_option)
	If a_option == _oidTarget
		SetMenuDialogStartIndex(_freezeTarget)
		SetMenuDialogDefaultIndex(1)
		SetMenuDialogOptions(_targetOptions)
	ElseIf a_option == _oidBones
		SetMenuDialogStartIndex(IndexFromMask(_freezeBones))
		SetMenuDialogDefaultIndex(2)
		SetMenuDialogOptions(_bonesOptions)
	EndIf
EndEvent

Event OnOptionMenuAccept(Int a_option, Int a_index)
	If a_option == _oidTarget
		If OFootBlockAPI.SetFreezeTarget(a_index)
			_freezeTarget = a_index
		EndIf
		SetMenuOptionValue(_oidTarget, _targetOptions[_freezeTarget])
	ElseIf a_option == _oidBones
		Int newMask = MaskFromIndex(a_index)
		If OFootBlockAPI.SetFreezeBones(newMask)
			_freezeBones = newMask
		EndIf
		SetMenuOptionValue(_oidBones, _bonesOptions[IndexFromMask(_freezeBones)])
	EndIf
EndEvent
