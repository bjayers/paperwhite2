// Paper White 2: the DexNav's lists for the C-Gear's DexNav page: the DexNav app's own code
// (src/paperwhite2/ov303/paperwhite2_dexnav_data.c), compiled into this overlay too under the names that
// paperwhite2/cgear_dexnav_names.h gives it, since overlay 82 runs with the field, when overlay 303 can't be loaded.
// The copy costs the DS arena nothing, where moving the code to ARM9 main would cost its size
// clang-format off
#include "paperwhite2/cgear_dexnav_names.h"
#include "../ov303/paperwhite2_dexnav_data.c"
// clang-format on
