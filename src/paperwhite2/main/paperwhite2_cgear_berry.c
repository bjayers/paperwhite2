#include "types.h"
#include "paperwhite2/cgear_berry.h"

// Paper White 2: the C-Gear berry page's request (include/paperwhite2/cgear_berry.h)

static CGearBerryRequest sRequest;

void PaperWhite2_CGearBerry_Show(u32 item, u32 species) {
    sRequest.item = item;
    sRequest.species = species;
    sRequest.shown = TRUE;
    sRequest.serial++;
}

void PaperWhite2_CGearBerry_Hide(void) {
    if (sRequest.shown) {
        sRequest.shown = FALSE;
        sRequest.serial++;
    }
}

const CGearBerryRequest *PaperWhite2_CGearBerry_GetRequest(void) {
    return &sRequest;
}
