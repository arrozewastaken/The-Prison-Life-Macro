#Requires AutoHotkey v2.0
#SingleInstance Force
KeyHistory 0
ListLines 0
InstallKeybdHook
InstallMouseHook

D := 0        ; ms per tap
Hold := 10     ; ms holding fire on slot 2
Gap := 0     ; rest between cycles (raise for more FPS)

SendMode "Event"
SetKeyDelay -1, -1
SetMouseDelay -1

Ini := A_ScriptDir "\AutoSR.ini"
Current := ""
D := Integer(IniRead(Ini, "Settings", "D", D))
Hold := Integer(IniRead(Ini, "Settings", "Hold", Hold))
Gap := Integer(IniRead(Ini, "Settings", "Gap", Gap))
Enabled := false   ; [ turns on, ] turns off
Slots := Max(2, Min(9, Integer(IniRead(Ini, "Settings", "Slots", 2))))
UseShift := IniRead(Ini, "Settings", "Shift", "1") = "1"
CanRun := (*) => Enabled && WinActive("ahk_exe RobloxPlayerBeta.exe")

Current := GetKeyName(IniRead(Ini, "Settings", "Key", "LButton"))
HotIf CanRun
Hotkey "~*$" Current, Run_SR
HotIfWinActive "ahk_exe RobloxPlayerBeta.exe"
Hotkey "~*$" GetKeyName(IniRead(Ini, "Settings", "On", "[")), (*) => SetEnabled(true)
Hotkey "~*$" GetKeyName(IniRead(Ini, "Settings", "Off", "]")), (*) => SetEnabled(false)
HotIf

SetEnabled(state)
{
    global Enabled := state
}

Run_SR(*)
{
    key := Current
    DllCall("winmm\timeBeginPeriod", "UInt", 1)   ; precise timing only while firing
    while Enabled && GetKeyState(key, "P") && WinActive("ahk_exe RobloxPlayerBeta.exe")
    {
        Tap("1")
        Tap("LButton")       ; slot 1: instant click
        Loop Slots - 1       ; slots 2 and up: hold fire
        {
            Tap(A_Index + 1)
            Tap("LButton", Hold)
        }
        if UseShift
            Tap("LShift")
        Sleep Gap
    }
    DllCall("winmm\timeEndPeriod", "UInt", 1)
}

Tap(key, time := -1)
{
    Send "{" key " down}"
    Sleep time < 0 ? D : time
    Send "{" key " up}"
    Sleep D
}


