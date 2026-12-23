// The fast routines for the serial bus in assembler (serial_read, serial_write), which the other
// tests replace with plain ones. Our own ACPTR ($FFA5) and CIOUT ($FFA8) stand in for the KERNAL's.
#include "check.h"
#include <fake/fakeio.h>
#pragma region(main, 0x0a00, 0xb000, , , {code, data, bss, heap, stack})
#pragma section(arena, 0, , , bss)
#pragma region(arena, 0xb000, 0xfe00, , , {arena})
#undef DBF_PLAIN_READ
#include "serial.inc"

#pragma bss(arena)
static char bus[1200], got[1200];             // what the drive sends, or gets
#pragma bss(bss)
static char *from, *to;
static unsigned left, bad;                    // bytes the drive has; it fails when 'bad' are left
__asm acptr {                                 // like the KERNAL's: a byte in A, the status in $90, Y stays
    tya
    pha
    ldy #0
    lda from
    sta $fb
    lda from + 1
    sta $fc
    lda ($fb), y
    sta $fd
    inc from
    bne a1
    inc from + 1
a1: lda left
    bne a2
    dec left + 1
a2: dec left
    ldx #0
    lda left
    cmp bad
    bne a3
    lda left + 1
    cmp bad + 1
    bne a3
    ldx #2
a3: lda left
    ora left + 1
    bne a4
    ldx #$40
a4: stx $90
    pla
    tay
    lda $fd
    rts
}
__asm ciout {                                 // X, Y and A stay
    pha
    sta $fd
    tya
    pha
    ldy #0
    lda to
    sta $fb
    lda to + 1
    sta $fc
    lda $fd
    sta ($fb), y
    inc to
    bne c1
    inc to + 1
c1: pla
    tay
    pla
    rts
}
static void install(unsigned at, void* fn) { *(char*)at = 0x4C; *(void**)(at + 1) = fn; }
static fkerr st(void) { return (fkerr)*(volatile char*)0x90; }
static unsigned read(unsigned has, unsigned n, unsigned fails = 0xFFFF, bool keep = true) {
    from = bus; left = has; bad = fails; memset(got, '#', sizeof(got)); fk_pstatus[2] = KRNIO_OK;
    unsigned r = serial_read(2, keep ? got : nullptr, n);
    CHECK(!keep || !memcmp(got, bus, r)); CHECK(got[keep ? r : 0] == '#');      // no more than that
    return r;
}
int main() {
    install(0xffa5, acptr); install(0xffa8, ciout); install(0xffb7, acptr);
    for (unsigned i = 0; i < 1200; i++) bus[i] = (char)(i * 7 + (i >> 8));
    fd_reset(); fk_setnam("X"); fk_open(2, 8, 2);
    static const unsigned n[] = {1, 2, 12, 255, 256, 257, 511, 512, 513, 1024, 1100};
    SECTION("reading: a part, all, more than there is"); for (byte i = 0; i < 11; i++) { check_info = n[i];
        EQ(read(1200, n[i]), n[i]); EQ(st(), KRNIO_OK); EQ(read(n[i], n[i]), n[i]); EQ(st(), KRNIO_EOF); EQ(read(n[i], n[i] + 1), n[i]); EQ(st(), KRNIO_EOF); EQ(read(n[i], 1150), n[i]);
        EQ(read(1200, n[i], 0xFFFF, false), n[i]); EQ(read(n[i], 1150, 0xFFFF, false), n[i]); }
    SECTION("an error on the way: that byte doesn't count"); for (byte i = 0; i < 11; i++) { check_info = n[i]; EQ(read(1200, 1150, 1200 - n[i]), n[i] - 1); EQ(st(), KRNIO_TIMEOUT); }
    SECTION("nothing to do"); EQ(read(5, 0), 0); fk_pstatus[2] = KRNIO_EOF; EQ(serial_read(2, got, 5), 0); EQ(serial_read(3, got, 5), 0);
    SECTION("writing"); for (byte i = 0; i < 11; i++) { check_info = n[i]; to = got; memset(got, '#', sizeof(got)); EQ(serial_write(2, bus, n[i]), n[i]); EQ(to - got, n[i]); CHECK(!memcmp(got, bus, n[i])); CHECK(got[n[i]] == '#'); }
    to = got; EQ(serial_write(2, bus, 0), 0); EQ(to - got, 0);
    return finish(0);
}
