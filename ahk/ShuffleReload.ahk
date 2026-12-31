#Requires AutoHotkey v2.0
#SingleInstance Force

Ini := A_ScriptDir "\ShuffleReload.ini"
parent := Integer(IniRead(Ini, "Settings", "Parent", 0))
if parent
    SetTimer(() => ProcessExist(parent) ? 0 : ExitApp(), 500)

Slots := Max(2, Min(9, Integer(IniRead(Ini, "Settings", "Slots", 2))))
Delay := Integer(IniRead(Ini, "Settings", "Delay", 30))
KeyName := GetKeyName(IniRead(Ini, "Settings", "Key", "F2"))

SendMode("Event")
SetKeyDelay(-1, 10)

#Include "GunSound.ahk"
#Include "Chat.ahk"
ReloadSound := LoadSound("reload", IniRead(Ini, "Settings", "Sound", ""), Integer(IniRead(Ini, "Settings", "Volume", 50)))

WatchChat(GetKeyName(IniRead(Ini, "Settings", "Chat", "")), (*) => 0)

; Normal keybind and Shift + keybind. While chatting the key types as usual.
HotIf (*) => !Chatting
Hotkey("$" KeyName, ShuffleReload)
Hotkey("$+" KeyName, ShuffleReload)
HotIf

ShuffleReload(*)
{
    global Slots, Delay

    if !WinActive("ahk_exe RobloxPlayerBeta.exe")
        return

    PlayGunSound(ReloadSound) ; once per reload

    ; Temporarily release Shift
    shiftWasDown := GetKeyState("Shift", "P")
    if shiftWasDown
        Send("{Shift up}")

    ; Cycle through slots and reload
    Loop Slots {
        if Chatting          ; chat opened mid-reload: stop typing
            return
        Send(String(A_Index))
        Sleep(Delay)
        if Chatting
            return
        Send("r")
        Sleep(Delay)
    }

    if Chatting
        return

    ; Press the last slot again to unequip
    Send(String(Slots))

    ; Restore Shift if physically held
    if shiftWasDown && GetKeyState("Shift", "P")
        Send("{Shift down}")
}