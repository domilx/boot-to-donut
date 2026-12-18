#include <demo/donut.h>
#include "platform.h"

void Kernel_Main() {
    Platform_Initialize();
    Donut_Run();
    Platform_Halt();
}
