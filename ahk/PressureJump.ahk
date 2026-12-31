; Pressure Jump v3, adapted from ORBPLM.
; Copyright (c) 2026 Jacob Boulanger (orbitthegreatest).
; Source: https://orbplm.pages.dev/ and https://gitlab.com/tutotout01/orbitprisonlifemacro
; Distributed under the MIT License; see THIRD_PARTY_NOTICES.md.
#Requires AutoHotkey v2.0
#SingleInstance Force
SendMode("Input")
SetKeyDelay(-1, -1)
DllCall("Winmm\timeBeginPeriod", "UInt", 1)
OnExit((*) => (DllCall("Winmm\timeEndPeriod", "UInt", 1), 0))

Ini := A_ScriptDir "\PressureJump.ini"
parent := Integer(IniRead(Ini, "Settings", "Parent", 0))
Busy := false
SetTimer(CheckStop, 50)

CS := Float(IniRead(Ini, "Settings", "CS", 1.20))
FPS := Integer(IniRead(Ini, "Settings", "FPS", 240))
Freeze := Integer(IniRead(Ini, "Settings", "Freeze", 0))

Pix := Round((360 / (CS > 0 ? CS : 0.01)) * (359 / 360) * (359 / 360) * A_ScreenDPI / 96)
Delay := Max(1, Floor(1000 / Max(1, Min(FPS, 240))))

Hotkey GetKeyName(IniRead(Ini, "Settings", "Key", "q")), Glitch

CheckStop() {
    global Busy, Ini, parent
    if Busy
        return
    if Integer(IniRead(Ini, "Settings", "Stop", 0)) || (parent && !ProcessExist(parent))
        ExitApp()
}

Glitch(*)
{
    global Busy
    if Busy
        return
    if !WinActive("ahk_exe RobloxPlayerBeta.exe")
        return

    Busy := true
    try {
        Send("{LShift down}")
        ; Stand up from crouch.
        SendLevel(1)
        Send("{sc02E down}{sc02E up}")
        SendLevel(0)
        if !Freeze
            DllCall("Sleep", "UInt", 6)

        ; Jump.
        Send("{sc039 down}")
        DllCall("Sleep", "UInt", Freeze ? 20 : 50)
        Send("{sc039 up}")

        if Freeze {
            try {
                SetRoblox("NtSuspendProcess")
                DllCall("Sleep", "UInt", Freeze)
            } finally SetRoblox("NtResumeProcess")
            DllCall("Sleep", "UInt", 14)
        } else
            DllCall("Sleep", "UInt", 4)

        ; Alternate left and right mouse movement for 200 ms.
        start := A_TickCount
        while A_TickCount - start <= 200 {
            Move(Pix)
            DllCall("Sleep", "UInt", Delay)
            Move(-Pix)
            DllCall("Sleep", "UInt", Delay)
        }
    } finally {
        try {
            Send("{LShift up}")
        } finally Busy := false
    }
    KeyWait(GetKeyName(IniRead(Ini, "Settings", "Key", "q")))
}

Move(dx) {
    sent := 0
    Loop 3 {
        target := Round(dx * A_Index / 3)
        DllCall("mouse_event", "UInt", 1, "Int", target - sent, "Int", 0, "UInt", 0, "UPtr", 0)
        sent := target
    }
}

SetRoblox(fn) {
    if !(pid := ProcessExist("RobloxPlayerBeta.exe"))
        return
    if h := DllCall("OpenProcess", "UInt", 0x0800, "Int", 0, "UInt", pid, "Ptr") {
        DllCall("ntdll\" fn, "Ptr", h)
        DllCall("CloseHandle", "Ptr", h)
    }
}
