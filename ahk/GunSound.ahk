; Shared by AutoSR.ahk and ShuffleReload.ahk.

; Reads a 16-bit WAV into memory and applies the volume (0-100) to its samples,
; so the slider does not change the volume of anything else on the PC.
LoadSound(folder, name, volume)
{
    path := A_ScriptDir "\sounds\" folder "\" name ".wav"
    if name = "" || volume <= 0 || !FileExist(path)
        return 0
    buf := FileRead(path, "RAW")
    pos := 12, bits := 16
    while pos + 8 <= buf.Size
    {
        id := StrGet(buf.Ptr + pos, 4, "CP0")
        size := NumGet(buf, pos + 4, "UInt")
        if id = "fmt "
            bits := NumGet(buf, pos + 22, "UShort")
        else if id = "data"
        {
            if bits = 16 && volume < 100
            {
                at := pos + 8
                Loop Min(size, buf.Size - at) // 2
                {
                    NumPut("Short", NumGet(buf, at, "Short") * volume // 100, buf, at)
                    at += 2
                }
            }
            break
        }
        pos += 8 + size + (size & 1)
    }
    return buf
}

; Builds a loop that sounds like a new copy of the sound starting every `ms`
; milliseconds, with the copies overlapping. Mixed once, so the timing is exact
; and nothing extra runs while you shoot.
RepeatSound(wav, ms)
{
    pos := 12, rate := 0, data := 0
    while pos + 8 <= wav.Size
    {
        id := StrGet(wav.Ptr + pos, 4, "CP0")
        size := NumGet(wav, pos + 4, "UInt")
        if id = "fmt "
        {
            channels := NumGet(wav, pos + 10, "UShort")
            rate := NumGet(wav, pos + 12, "UInt")
            bits := NumGet(wav, pos + 22, "UShort")
        }
        else if id = "data"
        {
            data := pos + 8, size := Min(size, wav.Size - data)
            break
        }
        pos += 8 + size + (size & 1)
    }
    if !rate || !data || bits != 16
        return wav
    frames := Max(1, Round(rate * ms / 1000))
    count := frames * channels          ; samples in one interval
    mix := Buffer(count * 4, 0)
    peak := 0
    Loop size // 2
    {
        sample := NumGet(wav, data + (A_Index - 1) * 2, "Short")
        peak := Max(peak, Abs(sample))
        at := Mod(A_Index - 1, count) * 4
        NumPut("Int", NumGet(mix, at, "Int") + sample, mix, at)
    }
    mixPeak := 0
    Loop count
        mixPeak := Max(mixPeak, Abs(NumGet(mix, (A_Index - 1) * 4, "Int")))
    ; Overlapping copies add up, so scale back to avoid distortion.
    scale := mixPeak > peak ? peak / mixPeak : 1

    copies := Ceil(rate / frames)       ; at least one second of audio
    bytes := count * 2
    out := Buffer(44 + bytes * copies, 0)
    StrPut("RIFF", out.Ptr, 4, "CP0")
    NumPut("UInt", out.Size - 8, out, 4)
    StrPut("WAVEfmt ", out.Ptr + 8, 8, "CP0")
    NumPut("UInt", 16, "UShort", 1, "UShort", channels, "UInt", rate
        , "UInt", rate * channels * 2, "UShort", channels * 2, "UShort", 16, out, 16)
    StrPut("data", out.Ptr + 36, 4, "CP0")
    NumPut("UInt", bytes * copies, out, 40)
    Loop count
        NumPut("Short", Round(NumGet(mix, (A_Index - 1) * 4, "Int") * scale), out, 44 + (A_Index - 1) * 2)
    Loop copies - 1
        DllCall("RtlMoveMemory", "Ptr", out.Ptr + 44 + A_Index * bytes, "Ptr", out.Ptr + 44, "UPtr", bytes)
    return out
}

PlayGunSound(buf, loop_ := false)
{
    ; SND_ASYNC | SND_NODEFAULT | SND_MEMORY, plus SND_LOOP to repeat
    if buf
        DllCall("winmm\PlaySoundW", "Ptr", buf, "Ptr", 0, "UInt", loop_ ? 0xF : 0x7)
}

StopGunSound()
{
    DllCall("winmm\PlaySoundW", "Ptr", 0, "Ptr", 0, "UInt", 0)
}
