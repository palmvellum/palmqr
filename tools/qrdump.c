/*
 * qrdump — host-side helper for the README screenshots. Encodes a sample
 * payload with the SAME qrcodegen the app uses and prints the module matrix
 * (size on line 1, then rows of 0/1) so make_screens.py renders a real,
 * scannable QR. Not part of the Palm build.
 *
 *   clang -O2 -DNDEBUG -I src tools/qrdump.c src/qrcodegen.c -o /tmp/qrdump
 */
#include <stdio.h>
#include "qrcodegen.h"

int main(int argc, char **argv)
{
    const char *text = (argc > 1) ? argv[1] : "PalmQR";
    uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(10)];
    uint8_t tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(10)];
    int size, x, y;

    if (!qrcodegen_encodeText(text, tmp, qr,
            qrcodegen_Ecc_LOW, 1, 10, qrcodegen_Mask_AUTO, 1)) {
        fprintf(stderr, "encode failed\n");
        return 1;
    }
    size = qrcodegen_getSize(qr);
    printf("%d\n", size);
    for (y = 0; y < size; y++) {
        for (x = 0; x < size; x++)
            putchar(qrcodegen_getModule(qr, x, y) ? '1' : '0');
        putchar('\n');
    }
    return 0;
}
