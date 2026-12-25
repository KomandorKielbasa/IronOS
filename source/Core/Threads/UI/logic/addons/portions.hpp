#ifndef PORTIONS_HPP_
#define PORTIONS_HPP_
#include <stdint.h>

bool    tipNeedsRest();                                                      // Setup.cpp: a tip that reads too high for long after a pulse
bool    readingSettled();                                                    // Setup.cpp: the last measurement was a settled one
int32_t portions(int32_t target, int32_t temp, bool settled, int32_t power); // x10 W; once per control cycle, target 0 resets
int32_t portionsAverage();
int     readingExcess(); // Setup.cpp: by how many °C the reading right after the last portion was above the settled one
#endif
