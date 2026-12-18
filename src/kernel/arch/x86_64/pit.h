#pragma once

#define PIT_FREQUENCY 1193182
#define PIT_COUNTS_PER_WRAP 32768

void x86_64_PIT_WaitWrap();
