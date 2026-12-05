#pragma once

#include <afxwin.h>
#include <cstdint>

// Custom Window Messages used for Worker Thread -> COdin3Dlg UI notifications
enum OdinWindowMessage : UINT {
    WM_ODIN_PORT_START    = 0x0FB8, // Download started / total binary size
    WM_ODIN_PORT_COMPLETE = 0x0FB9, // Port completed or all threads done (comPort == -1)
    WM_ODIN_PORT_PROGRESS = 0x0FBA, // Byte progress & current partition label
    WM_ODIN_PORT_ERROR    = 0x0FBB, // Error message / failure
    WM_ODIN_LOG_MESSAGE   = 0x0FBC, // Log message (<ID:slot/COM> or <OSM>)
    WM_ODIN_PORT_EVENT    = 0x0FBD, // Port status event (100=Added, 101=Removed, 102=Reset)
    WM_ODIN_AUTOSTART     = 0x13A1, // Trigger auto-start check on device arrival
    WM_GUNZIP_CONTROL     = 0x1404  // CGunzipDlg thread control (1=Start, 2=Progress, 3=Done)
};

#pragma pack(push, 4)
struct OdinUiNotification {
    int32_t comPort;   // COM port number, or -1 for global <OSM>
    wchar_t text[130]; // UTF-16 message / partition name
    int32_t param1;    // error/event code or low 32 bits of uint64
    int32_t param2;    // secondary param or high 32 bits of uint64
};
#pragma pack(pop)

extern UINT g_wmOdinBroadcast;
