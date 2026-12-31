; Intelligent Chat, shared by AutoSR.ahk, SmartSprint.ahk and ShuffleReload.ahk.
; The chat key pauses the macro and Enter resumes it.
Chatting := false

; A blank key means Intelligent Chat is switched off.
WatchChat(chatKey, onOpen)
{
    if chatKey = ""
        return
    HotIfWinActive "ahk_exe RobloxPlayerBeta.exe"
    Hotkey "~*$" chatKey, (*) => OpenChat(onOpen)
    Hotkey "~*$Enter", (*) => CloseChat()
    Hotkey "~*$NumpadEnter", (*) => CloseChat()
    HotIf
}

OpenChat(onOpen)
{
    global Chatting := true
    onOpen()
}

CloseChat()
{
    global Chatting := false
}
