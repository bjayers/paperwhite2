#ifndef PAPERWHITE2_CGEAR_BERRY_H
#define PAPERWHITE2_CGEAR_BERRY_H

#include "types.h"

// Paper White 2: the C-Gear's berry page (docs/paperwhite2/design/pokemon-interaction.md, 6.5), shown on the touch
// screen while the interaction menu's berry list is open. The menu
// (src/paperwhite2/ov012/paperwhite2_interact_commands.c) asks for it here, in ARM9 main
// (src/paperwhite2/main/paperwhite2_cgear_berry.c); the C-Gear reads the request each frame and shows, changes or takes
// down the page

// The berry shown (its item) and the species the menu is for (0 for none), shown at once or changed
void PaperWhite2_CGearBerry_Show(u32 item, u32 species);
void PaperWhite2_CGearBerry_Hide(void);

// The request, for the C-Gear: whether the page is wanted, its berry and species, and a count that changes with each
// request, so that the page sees a new one
typedef struct {
    u16 item;
    u16 species;
    u8 shown;
    u8 serial;
} CGearBerryRequest;

const CGearBerryRequest *PaperWhite2_CGearBerry_GetRequest(void);

#endif // PAPERWHITE2_CGEAR_BERRY_H
