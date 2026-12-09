// DWC's initialization of the Wi-Fi settings (TWL-DWC 5.3, bm). The file name is a guess after DWC_BM_Init, which this
// is; nothing in the ROM ties the function to dwc_backup.c or to the checks of dwc_bm_check.c, whose functions it
// calls.

#include "bm_internal.h"
#include "dwc/bm.h"
#include "nitro/mi.h"
#include "nitro/os.h"

// Paper White 2: Wi-Fi Connection never starts: only the wireless overlays call DWC_InitForProduction, and the boot no
// longer starts the Wi-Fi library (design/wireless-shells.md, the final pass, round 2). Only stubs for what the
// wireless overlays still link to are left, returning what the original does with DWC never started
#ifdef PAPERWHITE2
int DWC_BM_Init(void *work) {
    return 0;
}

#else

// DWC_BM_Init: checks the Wi-Fi settings, and repairs them where they can be, for the kind of console the game runs
// on, then keeps the Wi-Fi ID that they hold. The work area is 0x1000 bytes
int DWC_BM_Init(void *work) {
    int result;

    MI_CpuFill8(work, 0, DWC_BM_INIT_WORK_SIZE);
    if (OS_IsRunOnTwl()) {
        result = NCFG_CheckConfigEx(work);
    } else {
        result = NCFG_CheckConfig(work);
    }
    MI_CpuFill8(work, 0, DWC_BM_INIT_WORK_SIZE);
    if (!DWCBm_ReadAllNtrPages(work)) {
        return DWC_BM_INIT_READ_ERROR;
    }
    DWCi_BACKUPlSetWiFi(((DWCMemPage *)work)->wifi);
    return result;
}

#endif // PAPERWHITE2
