#Requires AutoHotkey v2.0
#SingleInstance Force
InstallKeybdHook ; needed to tell your finger apart from keys that scripts send
InstallMouseHook
Ini := A_ScriptDir "\SmartSprint.ini"
parent := Integer(IniRead(Ini, "Settings", "Parent", 0))
if parent
    SetTimer(() => ProcessExist(parent) ? 0 : ExitApp(), 500)
#Include "Chat.ahk"
shiftToggled := false
key := GetKeyName(IniRead(Ini, "Settings", "Key", "LShift"))
; Blank while Auto Shoot integration is disabled.
onKey := GetKeyName(IniRead(Ini, "Settings", "On", ""))
; Only takes over the key inside Roblox, so Shift works normally elsewhere.
InGame := (*) => !Chatting && WinActive("ahk_exe RobloxPlayerBeta.exe")
HotIf InGame
Hotkey "$*" key, Toggle
Hotkey "$*sc02E", CrouchAndStop ; C (crouch) also turns sprint off; C still reaches the game
if onKey != ""
    Hotkey "~*$" onKey, SprintOn ; Auto Shoot's ON key also starts sprinting
HotIf
WatchChat(GetKeyName(IniRead(Ini, "Settings", "Chat", "")), SprintOff)
SetTimer(Watch, 50)

CrouchAndStop(*)
{
    SprintOff()
    KeyWait("sc02E")
    Send("{c}")
}

Toggle(*)
{
    global shiftToggled, key

    if shiftToggled
        SprintOff()
    else
        SprintOn()

    KeyWait(key, "P")
}

SprintOn(*)
{
    global shiftToggled := true
    Send("{LShift down}")
}

SprintOff(*)
{
    global shiftToggled
    if shiftToggled {
        shiftToggled := false
        Send("{LShift up}")
    }
}

Watch()
{
    global shiftToggled

    if !WinActive("ahk_exe RobloxPlayerBeta.exe")
        SprintOff()
    else if shiftToggled && !GetKeyState("LShift")
        Send("{LShift down}")
}

OnExit((*) => Send("{LShift up}"))
