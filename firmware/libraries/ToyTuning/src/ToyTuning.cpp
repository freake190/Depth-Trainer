#include <stdint.h>
#include "ToyTuning.h"
volatile int toyTuneKHz = 0;
volatile int toyTuneCount = 0;
volatile bool toyTuneAll = false;
extern "C" {
void __real_rfpll_set_freq(int mhz, int xtal, int khz, uint8_t* out);
void __wrap_rfpll_set_freq(int mhz, int xtal, int khz, uint8_t* out) {
  if (toyTuneAll || (mhz >= 2400 && mhz <= 2408)) { khz += toyTuneKHz; toyTuneCount = toyTuneCount + 1; }
  __real_rfpll_set_freq(mhz, xtal, khz, out);
}
}
