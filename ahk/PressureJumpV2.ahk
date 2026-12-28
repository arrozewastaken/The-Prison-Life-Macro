#Requires AutoHotkey v2.0

; to use crouch and put head under a part then press keybind to glitch

#SingleInstance Force
SetWorkingDir(A_ScriptDir)
SendMode("Input")
SetKeyDelay(-1, -1) ; no extra delay if Input falls back to Event
DllCall("Winmm\timeBeginPeriod", "UInt", 1)

; you need to manually set this to a number
Ini := A_ScriptDir "\PressureJumpV2.ini"
CS := Float(IniRead(Ini, "Settings", "CS", 1.20))

; ignore, this is the equation to do turn
Num(name, def) => Integer(IniRead(Ini, "Settings", name, def))
Spin := Round(Num("Angle", 180) * Float(IniRead(Ini, "Settings", "Factor", 2.5)) / CS)

; EXPERIMENTAL
FREEZE := IniRead(Ini, "Settings", "Freeze", "0") = "1" ; freeze keybind is middle mouse button

; dont change this!
Spins := Num("Spins", 20)
Jump := Num("Jump", 50)
FreezeJump := Num("FreezeJump", 20)
FreezeHold := Num("FreezeHold", 100)
Pre := Num("Pre", 14)
SpinDelay := Num("SpinDelay", 8)

; Registered like the original "Q::" (no HotIf), so AHK needs no keyboard hook.
; A hook gets removed and reinstalled around each Send, which shifts the timing.
Hotkey IniRead(Ini, "Settings", "Key", "q"), Glitch

Glitch(*)
{
    if !WinActive("ahk_exe RobloxPlayerBeta.exe")
        return
    Send("c")

    Send("{Space down}")
    if FREEZE
        DllCall("Sleep", "UInt", FreezeJump)
    else
        DllCall("Sleep", "UInt", Jump)
    Send("{Space up}")

    if (FREEZE)
    {
        DllCall("mouse_event", "UInt", 0x0020, "UInt", 0, "UInt", 0, "UInt", 0, "UPtr", 0)
        DllCall("Sleep", "UInt", FreezeHold)
        DllCall("mouse_event", "UInt", 0x0040, "UInt", 0, "UInt", 0, "UInt", 0, "UPtr", 0)
    }

    DllCall("Sleep", "UInt", Pre)

    Loop Spins
    {
        DllCall("mouse_event", "UInt", 0x0001, "Int", Spin, "Int", 0, "UInt", 0, "UPtr", 0)

        DllCall("Sleep", "UInt", SpinDelay)
    }
}

