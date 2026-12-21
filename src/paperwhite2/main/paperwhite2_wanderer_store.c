#include "types.h"
#include "paperwhite2/wanderers.h"

// Paper White 2: the wanderers' population, kept in ARM9 main so that it outlives the field's overlay, which a battle
// unloads (paperwhite2/wanderers.h; docs/paperwhite2/encounters.md, "Wanderers: kept, and the route's population").
// Overlay 36's paperwhite2_wanderers.c owns what is in it; it's empty at boot, and so after a reset

static WandererStore sWandererStore;

WandererStore *PaperWhite2_WandererStore(void) {
    return &sWandererStore;
}
