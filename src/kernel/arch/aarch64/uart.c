#include "uart.h"
#include "mmio.h"

#define UART_BASE 0x09000000UL
#define UART_DR 0x00
#define UART_FR 0x18
#define UART_FR_TXFF (1 << 5)

static void Uart_Put(char c) {
    while (mmio_read32(UART_BASE + UART_FR) & UART_FR_TXFF)
        ;
    mmio_write32(UART_BASE + UART_DR, (uint8_t)c);
}

void Uart_Write(char c) {
    if (c == '\n')
        Uart_Put('\r');
    Uart_Put(c);
}
