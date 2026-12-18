#pragma once
#include <stdbool.h>
#include <stdint.h>

bool i8259_Initialize(uint8_t offset);
void i8259_Acknowledge(int irq);
