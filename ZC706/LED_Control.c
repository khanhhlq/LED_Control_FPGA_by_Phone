// Adapted for ZC706: send a 4-bit value to the FPGA via UIO.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include "./FPGA_Driver.c"

// Byte offset 0x00 converted to a 32-bit word offset.
#define LED_BASE_PHYS (0x00u >> 2)

int main(int argc, char *argv[])
{
    char *end;
    long N;

    if (argc != 3 || strcmp(argv[1], "-n") != 0) {
        fprintf(stderr, "Usage: %s -n <0-15>\n", argv[0]);
        return EXIT_FAILURE;
    }

    errno = 0;
    N = strtol(argv[2], &end, 10);
    if (errno || end == argv[2] || *end != '\0' || N < 0 || N > 15) {
        fprintf(stderr, "Error: value must be an integer from 0 to 15 (4-bit).\n");
        return EXIT_FAILURE;
    }

    if (fpga_open() != 1) {
        fprintf(stderr, "Failed to open FPGA device.\n");
        return EXIT_FAILURE;
    }

    // Write a 32-bit AXI register; its low 4 bits drive the LEDs.
    *(MY_IP_info.pio_32_mmap + LED_BASE_PHYS) = (U32)N;
    printf("Sent value %ld (0x%02lX) to FPGA.\n", N, (unsigned long)N);
    fpga_close();
    return EXIT_SUCCESS;
}
