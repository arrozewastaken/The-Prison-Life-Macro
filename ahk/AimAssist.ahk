#Requires AutoHotkey v2.0
#SingleInstance Force
Persistent
InstallKeybdHook ; tells your finger apart from clicks that Auto Shoot sends
InstallMouseHook

; Experimental / unsupported. Settings come from the app's sliders.
Ini := A_ScriptDir "\AimAssist.ini"
parent := Integer(IniRead(Ini, "Settings", "Parent", 0))
if parent
    SetTimer(() => ProcessExist(parent) ? 0 : ExitApp(), 500)
Setting(name, fallback) => Number(IniRead(Ini, "Settings", name, fallback))
#Include "Chat.ahk"

; ===== SETTINGS =====
TriggerKey  := GetKeyName(IniRead(Ini, "Settings", "Key", "LButton")) ; the Auto Shoot key
Window      := Setting("Window", 20)
BoxSize     := Setting("BoxSize", 20)
ShakePct    := Setting("ShakePct", 5) / 100
StraightMin := Setting("StraightMin", 85) / 100
PushPct     := Setting("PushPct", 10) / 100
PushMin     := Setting("PushMin", 5)
PushEvery   := Setting("PushEvery", 120)
Reversals   := Setting("Reversals", 2)
Pull        := Setting("Pull", 15) / 100
MaxPull     := Setting("MaxPull", 8)
FloatSpeed := Setting("FloatSpeed", 20) / 100
TrackingStrength := Setting("TrackingStrength", 100) / 100
OnlyWhenStill := Setting("OnlyWhenStill", 1) != 0
; Variable actuation: slightly weaker push when the cursor is close to the middle of Roblox.
VariableActuation := Setting("VariableActuation", 1)
CoordMode "Mouse", "Client"

; ===== STATE =====
RawX := 0, RawY := 0
History := []
BackX := 0, BackY := 0
LastPush := 0
ShakeDir := 1
CarryX := 0, CarryY := 0 ; fractions of a pixel kept while the push is reduced

TargetMap := 0
TargetView := 0
TargetRefresh := 0
OpenTargets()

WatchChat(GetKeyName(IniRead(Ini, "Settings", "Chat", "")), () => 0)
RegisterRawMouse()
OnMessage(0x00FF, OnRawInput)
SetTimer(Tick, 20)
OnExit((*) => (Flush(), UnmapTargets()))

Tick() {
    global BackX, BackY, LastPush, ShakeDir, CarryX, CarryY

    ; only while the Auto Shoot key is physically held, inside Roblox and not chatting
    if Chatting || !GetKeyState(TriggerKey, "P") || !WinActive("ahk_exe RobloxPlayerBeta.exe") {
        Flush()
        History.Length := 0
        return
    }

    ; second half of a forward/back push
    if BackX || BackY {
        Flush()
        return
    }

    History.Push({x: RawX, y: RawY})
    if History.Length > Window
        History.RemoveAt(1)
    if History.Length < Window {
        TrackTarget()
        return
    }

    first := History[1], last := History[History.Length]
    minX := maxX := first.x, minY := maxY := first.y
    sumX := 0, sumY := 0, path := 0
    turns := 0, dir := 0, peak := first.x, prev := first

    for p in History {
        minX := Min(minX, p.x), maxX := Max(maxX, p.x)
        minY := Min(minY, p.y), maxY := Max(maxY, p.y)
        sumX += p.x, sumY += p.y
        path += Sqrt((p.x - prev.x)**2 + (p.y - prev.y)**2)
        prev := p

        ; count horizontal reversals, ignoring tiny wobbles
        if dir = 0 {
            if Abs(p.x - peak) >= 4
                dir := p.x > peak ? 1 : -1, peak := p.x
        } else if (p.x - peak) * dir > 0 {
            peak := p.x
        } else if Abs(p.x - peak) >= 4 {
            turns += 1, dir := -dir, peak := p.x
        }
    }

    if (maxX - minX <= BoxSize && maxY - minY <= BoxSize) {
        ; STILL: small shake
        amp := Max(1, Round(BoxSize * ShakePct))
        MoveMouse(amp * ShakeDir, 0)
        ShakeDir := -ShakeDir
    } else if (turns >= Reversals) {
        ; SIDE TO SIDE: drift toward the average position
        dx := (sumX / History.Length - last.x) * Pull
        dy := (sumY / History.Length - last.y) * Pull
        MoveMouse(Clamp(dx, MaxPull), Clamp(dy, MaxPull))
    } else {
        ; ONE DIRECTION: push forward, pull back on the next tick
        nx := last.x - first.x, ny := last.y - first.y
        net := Sqrt(nx**2 + ny**2)
        if (path > 0 && net / path >= StraightMin && A_TickCount - LastPush >= PushEvery) {
            push := Max(PushMin, net * PushPct)
            scale := Actuation()
            if scale < 1 {
                ; without the carry, rounding would hide a 10% cut on small pushes
                wantX := nx / net * push * scale + CarryX, wantY := ny / net * push * scale + CarryY
                fx := Round(wantX), fy := Round(wantY)
                CarryX := wantX - fx, CarryY := wantY - fy
            } else {
                fx := Round(nx / net * push), fy := Round(ny / net * push)
                CarryX := 0, CarryY := 0
            }
            MoveMouse(fx, fy)
            BackX := -fx, BackY := -fy
            LastPush := A_TickCount
        } else {
            TrackTarget()
        }
    }
}

TrackTarget() {
    global FloatSpeed, TrackingStrength, OnlyWhenStill, MaxPull
    if OnlyWhenStill && IsWASDDown()
        return

    target := FindTarget()
    if !target
        return

    dx := target.dx * TrackingStrength
    dy := target.dy * TrackingStrength
    if FloatSpeed < 1 {
        dx := Clamp(dx * FloatSpeed, MaxPull)
        dy := Clamp(dy * FloatSpeed, MaxPull)
    }
    if dx || dy
        MoveMouse(dx, dy)
}

; 0.9 at the exact middle, rising to 1 at 15% of the window height away and beyond.
Actuation() {
    if !VariableActuation
        return 1
    WinGetClientPos(,, &width, &height, "A")
    MouseGetPos(&x, &y)
    away := Sqrt((x - width / 2)**2 + (y - height / 2)**2)
    return 0.9 + 0.1 * Min(1, away / (height * 0.15))
}

Flush() {
    global BackX, BackY
    if BackX || BackY
        MoveMouse(BackX, BackY)
    BackX := 0, BackY := 0
}

Clamp(v, limit) => Max(-limit, Min(limit, v))

IsWASDDown() {
    return GetKeyState("W", "P") || GetKeyState("A", "P") || GetKeyState("S", "P") || GetKeyState("D", "P")
}

FindTarget() {
    global TargetView
    global TargetRefresh
    if A_TickCount - TargetRefresh >= 500 {
        UnmapTargets()
        OpenTargets()
        TargetRefresh := A_TickCount
    }
    if !TargetView
        return 0

    firstVersion := NumGet(TargetView, 4, "UInt")
    if !firstVersion
        return 0
    if NumGet(TargetView, 0, "UInt") != 0x5441504D
        return 0
    if !NumGet(TargetView, 8, "UInt")
        return 0
    count := NumGet(TargetView, 12, "UInt")
    if count > 16
        count := 16
    if NumGet(TargetView, 4, "UInt") != firstVersion
        return 0

    MouseGetPos(&cursorX, &cursorY)
    WinGetClientPos(&clientX, &clientY,,, "A")
    screenX := clientX + cursorX, screenY := clientY + cursorY
    bestDistance := 0x7FFFFFFF, bestCenterDistance := 0x7FFFFFFF
    bestX := 0, bestY := 0, found := false
    loop count {
        base := 32 + (A_Index - 1) * 16
        left := NumGet(TargetView, base, "Int")
        top := NumGet(TargetView, base + 4, "Int")
        right := NumGet(TargetView, base + 8, "Int")
        bottom := NumGet(TargetView, base + 12, "Int")
        centerX := (left + right) // 2
        centerY := (top + bottom) // 2
        nearestX := Max(left, Min(screenX, right))
        nearestY := Max(top, Min(screenY, bottom))
        distance := (nearestX - screenX)**2 + (nearestY - screenY)**2
        centerDistance := (centerX - screenX)**2 + (centerY - screenY)**2
        if !found || distance < bestDistance || (distance = bestDistance && centerDistance < bestCenterDistance) {
            bestDistance := distance, bestCenterDistance := centerDistance
            bestX := centerX, bestY := centerY
            found := true
        }
    }
    return found ? {dx: bestX - screenX, dy: bestY - screenY} : 0
}

OpenTargets() {
    global TargetMap, TargetView
    TargetMap := DllCall("OpenFileMappingW", "UInt", 0x0004, "Int", 0,
        "WStr", "Local\TPMVisualAssistTargets", "Ptr")
    TargetView := TargetMap ? DllCall("MapViewOfFile", "Ptr", TargetMap,
        "UInt", 0x0004, "UInt", 0, "UInt", 0, "UPtr", 0, "Ptr") : 0
}

UnmapTargets() {
    global TargetMap, TargetView
    if TargetView
        DllCall("UnmapViewOfFile", "Ptr", TargetView)
    if TargetMap
        DllCall("CloseHandle", "Ptr", TargetMap)
    TargetView := 0, TargetMap := 0
}

MoveMouse(dx, dy) {
    dx := Round(dx), dy := Round(dy)
    if dx || dy
        DllCall("mouse_event", "UInt", 0x0001, "Int", dx, "Int", dy, "UInt", 0, "UPtr", 0)
}

RegisterRawMouse() {
    rid := Buffer(8 + A_PtrSize, 0)
    NumPut("UShort", 1, "UShort", 2, "UInt", 0x100, "Ptr", A_ScriptHwnd, rid)
    if !DllCall("RegisterRawInputDevices", "Ptr", rid, "UInt", 1, "UInt", rid.Size)
        throw OSError()
}

OnRawInput(wParam, lParam, *) {
    global RawX, RawY, TriggerKey, Chatting
    if Chatting || !GetKeyState(TriggerKey, "P")
        return
    static header := 8 + 2 * A_PtrSize
    raw := Buffer(64, 0), size := raw.Size
    if DllCall("GetRawInputData", "Ptr", lParam, "UInt", 0x10000003, "Ptr", raw,
        "UInt*", &size, "UInt", header, "Int") < 0
        return
    ; skip non-mouse data, injected moves (including our own) and absolute devices
    if NumGet(raw, 0, "UInt") != 0 || !NumGet(raw, 8, "Ptr") || (NumGet(raw, header, "UShort") & 1)
        return
    RawX += NumGet(raw, header + 12, "Int")
    RawY += NumGet(raw, header + 16, "Int")
}
