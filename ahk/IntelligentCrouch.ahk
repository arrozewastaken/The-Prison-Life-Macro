#Requires AutoHotkey v2.0
#SingleInstance Force
; Crouch weave: hold Space, or jump several times quickly, while sprinting.
SendMode "Event"       ; SendLevel only works in this mode
SetKeyDelay -1, -1
Ini := A_ScriptDir "\IntelligentCrouch.ini"
parent := Integer(IniRead(Ini, "Settings", "Parent", 0))
if parent
    SetTimer(() => ProcessExist(parent) ? 0 : ExitApp(), 500)
#Include "Chat.ahk"
Num(k, d) => Integer(IniRead(Ini, "Settings", k, d))
HoldMs := Num("HoldMs", 1500), Jumps := Num("Jumps", 3), WindowMs := Num("WindowMs", 1500)
CrouchMs := Num("CrouchMs", 150)
Reequip := Num("Reequip", 1)
Sprint := GetKeyName(IniRead(Ini, "Settings", "Sprint", "LShift"))
Equipped := 0, LastSlot := 1, SpaceDown := false, Presses := [], Busy := false
InstallKeybdHook
WatchChat(GetKeyName(IniRead(Ini, "Settings", "Chat", "")), (*) => 0)
; Own hook: Smart Bunnyhop's generated Space presses are flagged "injected" and must not count.
Callback := CallbackCreate(Keys, "F")
Hook := DllCall("SetWindowsHookExW", "Int", 13, "Ptr", Callback, "Ptr", DllCall("GetModuleHandleW", "Ptr", 0, "Ptr"), "UInt", 0, "Ptr")
OnExit((*) => (DllCall("UnhookWindowsHookEx", "Ptr", Hook), 0))

Keys(code, wParam, lParam)
{
    global Equipped, LastSlot, SpaceDown
    if code >= 0 && !Chatting && WinActive("ahk_exe RobloxPlayerBeta.exe") {
        vk := NumGet(lParam, 0, "UInt"), injected := NumGet(lParam, 8, "UInt") & 0x10
        down := wParam = 0x100 || wParam = 0x104
        ; follow which hotbar slot is out (pressing it again puts it away)
        if down && vk >= 0x31 && vk <= 0x39 {
            LastSlot := vk - 0x30
            Equipped := Equipped = LastSlot ? 0 : LastSlot
        }
        if vk = 0x20 && !injected {
            if down && !SpaceDown {
                SpaceDown := true
                SetTimer(Pressed, -1)
                SetTimer(Held, -HoldMs)
            } else if !down {
                SpaceDown := false
                SetTimer(Held, 0)
            }
        }
    }
    return DllCall("CallNextHookEx", "Ptr", 0, "Int", code, "Ptr", wParam, "Ptr", lParam, "Ptr")
}

Pressed()
{
    now := A_TickCount
    Presses.Push(now)
    while now - Presses[1] > WindowMs
        Presses.RemoveAt(1)
    if Presses.Length >= Jumps
        Weave()
}

Held()
{
    if SpaceDown
        Weave()
}

Running() => GetKeyState("LShift") && (GetKeyState("w", "P") || GetKeyState("a", "P") || GetKeyState("s", "P") || GetKeyState("d", "P"))

Press(key, time := 30)
{
    Send "{" key " down}"
    Sleep time
    Send "{" key " up}"
    Sleep 30
}

Weave()
{
    global Busy, Presses
    if Busy || Chatting || !WinActive("ahk_exe RobloxPlayerBeta.exe") || !Running()
        return
    Busy := true, Presses := []
    SendLevel 1            ; so Smart Sprint sees these presses
    Press(Sprint)          ; sprint off
    Press("sc02E", CrouchMs) ; crouch
    Press("sc02E")         ; stand up
    SendLevel 0
    if Reequip {           ; assumes a weapon is out: put it away, then take it out again
        slot := String(LastSlot)
        Press(slot)
        Press(slot)
    } else if Equipped
        Press(String(Equipped))
    SendLevel 1
    Press(Sprint)          ; sprint back on
    SendLevel 0
    Sleep 500
    Busy := false
}
