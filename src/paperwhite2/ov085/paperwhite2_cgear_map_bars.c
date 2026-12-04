// Paper White 2: the C-Gear's bars for its Map page (paperwhite2_cgear_map.c), the same code as the other pages'
// (src/paperwhite2/ov082/paperwhite2_cgear_bars.c): Map is overlay 85 and the pages overlays 82 and 84, which share one
// place in memory and never load together, so each has its own copy, this one under the names CGEAR_PAGES_MAP gives it
// (paperwhite2/cgear_bars.h)
#define CGEAR_PAGES_MAP

#include "../ov082/paperwhite2_cgear_bars.c"
