// Paper White 2: the C-Gear's bars for its Home page (src/ov079/c_gear_sw.c), the same code as the other pages'
// (src/paperwhite2/ov082/paperwhite2_cgear_bars.c): Home is overlay 79 and the pages overlay 82, which share one place
// in memory and never load together, so each has its own copy, this one under the names CGEAR_BARS_HOME gives it
// (paperwhite2/cgear_bars.h)
#define CGEAR_BARS_HOME

#include "../ov082/paperwhite2_cgear_bars.c"
