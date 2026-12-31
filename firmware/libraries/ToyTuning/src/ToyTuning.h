// The ESP32-C3 radio library fills a table with one entry per MHz (2400..2484) at start-up, calling
// rfpll_set_freq(MHz, crystal, offset in kHz, out) with offset 0. The linker flag in library.properties
// (--wrap) puts our function in between, so we can add an offset for the entries we choose.
//
// Love Spouse toy 5881 listens around Bluetooth channel 37 (2402 MHz) and tuned low: a spare ESP32-C3 worked from
// 0 to -450 kHz, best at -300 (measured with lovespouse_test_v2, 2026-12-30). The lowest WiFi channel is centred on
// 2412 MHz, so only 2400..2408 are shifted and WiFi keeps its exact frequencies.
#pragma once
extern volatile int toyTuneKHz;     // set BEFORE WiFi or Bluetooth starts; a change needs a restart
extern volatile int toyTuneCount;   // how many table entries were shifted; 0 = the fix is not active
extern volatile bool toyTuneAll;    // only for the radio test: shift the whole table (WiFi would not work then)
