#Requires AutoHotkey v2.0
#SingleInstance Force
SendMode("Input")
ProcessSetPriority("High")
DllCall("Winmm\timeBeginPeriod", "UInt", 1)
Ini := A_ScriptDir "\WallClip.ini"
parent := Integer(IniRead(Ini, "Settings", "Parent", 0))
if parent
    SetTimer(() => ProcessExist(parent) ? 0 : ExitApp(), 500)
Length := Integer(IniRead(Ini, "Settings", "Freeze", 750))
Hotkey GetKeyName(IniRead(Ini, "Settings", "Key", "F3")), Glitch

Glitch(*)
{
    if !WinActive("ahk_exe RobloxPlayerBeta.exe")
        return
    Send("{Blind}c")
    DllCall("Sleep", "UInt", 6)
    Send("{Blind}{MButton down}")
    DllCall("Sleep", "UInt", Length)
    Send("{Blind}{MButton up}")
}
