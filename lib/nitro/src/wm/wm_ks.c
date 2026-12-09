// The wireless manager's key sharing (libwm, TwlSDK's wm/ARM9/src/wm_ks.c, by its place in the library; ntrtwl's
// reconstruction of NitroSDK has the same file): the data sharing with two bytes of keys for every console. The names
// are NitroSDK's, as that reconstruction has them
#include "nitro/wm.h"

// Paper White 2: the DS wireless never starts: only the wireless overlays call WM_Init and the rest of the WM API
// (design/wireless-shells.md, the final pass, round 2). Only stubs for what they still link to are left
#ifdef PAPERWHITE2
WMErrCode WM_EndKeySharing(WMKeySetBuf *buf) {
    return 0;
}

WMErrCode WM_StartKeySharing(WMKeySetBuf *buf, u16 port) {
    return 0;
}

#else

// Shares with all the AIDs, in the double mode
WMErrCode WM_StartKeySharing(WMKeySetBuf *buf, u16 port) {
    return WM_StartDataSharing(buf, port, 0xffff, 2, TRUE);
}

WMErrCode WM_EndKeySharing(WMKeySetBuf *buf) {
    return WM_EndDataSharing(buf);
}

#endif // PAPERWHITE2
