#ifndef PAPERWHITE2_AMBIENTS_H
#define PAPERWHITE2_AMBIENTS_H

#include "types.h"
#include "struct_decls.h"

// Paper White 2: the ambients, sprites drawn without an actor on paths round their places
// (src/paperwhite2/ov036/paperwhite2_ambients.c; their records in paperwhite2/spawns.h)

// None out, for a field being made or freed (its billboards are new, or going); and the zone's ambients made when the
// zone or the field is new, and moved and animated, which the field's update calls every frame, after the actors'
// update
void PaperWhite2_AmbientsReset(void);
void PaperWhite2_AmbientsUpdate(Field *field);
// Whether an ambient draws, or waits for, an object code's sprite (which an actor's going doesn't unload then)
BOOL PaperWhite2_AmbientsUseObjCode(u16 objCode);

#endif // PAPERWHITE2_AMBIENTS_H
