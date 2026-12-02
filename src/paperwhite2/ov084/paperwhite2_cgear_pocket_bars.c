// Paper White 2: the C-Gear's bars for its Pocket page (paperwhite2_cgear_pocket.c), the same code as the other pages'
// (src/paperwhite2/ov082/paperwhite2_cgear_bars.c): Pocket is overlay 84 and the pages overlay 82, which share one place
// in memory and never load together, so each has its own copy, this one under the names CGEAR_PAGES_POCKET gives it
// (paperwhite2/cgear_bars.h)
#define CGEAR_PAGES_POCKET

#include "../ov082/paperwhite2_cgear_bars.c"
