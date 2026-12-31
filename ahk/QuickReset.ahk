#Requires AutoHotkey v2.0
#SingleInstance Force

Ini := A_ScriptDir "\QuickReset.ini"
parent := Integer(IniRead(Ini, "Settings", "Parent", 0))
if parent
    SetTimer(() => ProcessExist(parent) ? 0 : ExitApp(), 500)
Delay := Integer(IniRead(Ini, "Settings", "Delay", 121))

; Only works inside Roblox, so Esc and Enter are never sent to other programs.
HotIfWinActive "ahk_exe RobloxPlayerBeta.exe"
Hotkey "$" GetKeyName(IniRead(Ini, "Settings", "Key", "F4")), Reset
HotIf

Reset(*)
{
    Send "{Esc}"
    Sleep Delay
    Send "r"
    Sleep Delay
    Send "{Enter}"
}
