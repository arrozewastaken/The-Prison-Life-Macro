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
parent := Integer(IniRead(Ini, "Settings", "Parent", 0))
if parent
    SetTimer(() => ProcessExist(parent) ? 0 : ExitApp(), 500)
Current := ""
D := Integer(IniRead(Ini, "Settings", "D", D))
Hold := Integer(IniRead(Ini, "Settings", "Hold", Hold))
Gap := Integer(IniRead(Ini, "Settings", "Gap", Gap))
Enabled := false   ; [ turns on, ] turns off
Slots := Max(2, Min(9, Integer(IniRead(Ini, "Settings", "Slots", 2))))
UseShift := IniRead(Ini, "Settings", "Shift", "1") = "1"
; Optional per-slot timings; a slot without its own keeps the defaults above.
SlotTap := [], SlotHold := [], SlotWait := []
Loop 9 {
    n := A_Index
    SlotTap.Push(Integer(IniRead(Ini, "Settings", "S" n "D", D)))
    SlotHold.Push(Integer(IniRead(Ini, "Settings", "S" n "Hold", n = 1 ? D : Hold)))
    SlotWait.Push(Integer(IniRead(Ini, "Settings", "S" n "Wait", 0)))
}
#Include "GunSound.ahk"
#Include "Chat.ahk"
; Blank sound name means the gun sound is switched off.
ShotSound := LoadSound("fire", IniRead(Ini, "Settings", "Sound", ""), Integer(IniRead(Ini, "Settings", "Volume", 50)))
; 0 keeps the sound looping end to end; otherwise it plays every this many ms.
Interval := Integer(IniRead(Ini, "Settings", "Interval", 0))
if ShotSound && Interval > 0
    ShotSound := RepeatSound(ShotSound, Interval)
InGame := (*) => !Chatting && WinActive("ahk_exe RobloxPlayerBeta.exe")
CanRun := (*) => Enabled && !Chatting && WinActive("ahk_exe RobloxPlayerBeta.exe")

Current := GetKeyName(IniRead(Ini, "Settings", "Key", "LButton"))
HotIf CanRun
Hotkey "~*$" Current, Run_SR
HotIf InGame
Hotkey "~*$" GetKeyName(IniRead(Ini, "Settings", "On", "[")), (*) => SetEnabled(true)
Hotkey "~*$" GetKeyName(IniRead(Ini, "Settings", "Off", "]")), (*) => SetEnabled(false)
HotIf
WatchChat(GetKeyName(IniRead(Ini, "Settings", "Chat", "")), StopGunSound)

SetEnabled(state)
{
    global Enabled := state
}

Run_SR(*)
{
    key := Current
    DllCall("winmm\timeBeginPeriod", "UInt", 1)   ; precise timing only while firing
    PlayGunSound(ShotSound, true)        ; repeats until the key is released
    while Enabled && !Chatting && GetKeyState(key, "P") && WinActive("ahk_exe RobloxPlayerBeta.exe")
    {
        Loop Slots           ; by default slot 1 clicks and slots 2 and up hold fire
        {
            Tap(String(A_Index), -1, SlotTap[A_Index])
            Tap("LButton", SlotHold[A_Index], SlotTap[A_Index])
            Sleep SlotWait[A_Index]
        }
        ; Do not tap Shift if SmartSprint (or the user) is already holding it.
        if UseShift && !GetKeyState("LShift")
            Tap("LShift")
        Sleep Gap
    }
    StopGunSound()
    DllCall("winmm\timeEndPeriod", "UInt", 1)
}

Tap(key, time := -1, rest := -1)
{
    if Chatting          ; never type into the chat box
        return
    Send "{" key " down}"
    rest := rest < 0 ? D : rest
    Sleep time < 0 ? rest : time
    Send "{" key " up}"
    Sleep rest
}


