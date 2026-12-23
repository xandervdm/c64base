// Building big indexes: many sorted parts, drives that allow only a few open files, and
// stopping. Reading records ahead, on drives that can and can't jump to a place in a file.
#define PAGED 1
#include "indextest.h"

static byte passes, stop_at;
static bool stopping(byte pass, word, word) { if (pass > passes) passes = pass; return --stop_at == 0; }

int main() {
    static const byte n[] = {1, 40, 199};
    static const unsigned tmp[] = {230, 300, 1500};
    static const byte channels[] = {2, 3, 4, 5, 8, 9, 15};
    for (byte a = 0; a < 3; a++) {
        table(n[a]); attach();
        for (byte b = 0; b < 3; b++) for (byte c = 0; c < 7; c++) {
            SECTION("merging"); check_info = b * 10 + c;
            fd_channels = channels[c]; passes = 0; stop_at = 0; fd_max_open = 0;
            Error e = ix.build_big(t, c & 1, "A.64X", sorttmp, tmp[b], stopping);
            // (two files to read and one to write is the least)
            if (n[a] * 14u > tmp[b] && channels[c] < 3) { CHECK(e != OK); ix.release(); CHECK(fd_find("DBFIXA0") == nullptr); CHECK(fd_count() <= 2); }
            else { EQ(e, OK); in_order(c & 1, n[a]); ix.release(); EQ(fd_count(), 2); }
            ix.release();
        }
    }
    fd_channels = 15;
    SECTION("stopping");
    for (byte k = 1; k < 40; k++) {
        check_info = k; stop_at = k; attach();
        Error e = ix.build_big(t, 0, "A.64X", sorttmp, 230, stopping);
        if (stop_at) { EQ(e, OK); break; }
        CHECK(e != OK); ix.release(); t.park(); CHECK(fd_count() <= 2); EQ(fd_open_channels(), 1);
        EQ(ix.load(t, "A.64X") == OK, fd_count() == 2);        // (the one from before, or none)
    }
    SECTION("the drive is switched off at every moment"); table(60);
    unsigned moments = 0;
    for (unsigned k = 1; k < 3000; k += 4) {
        moments++;
        check_info = k; attach(); stop_at = 0; fd_ops = 0; fd_die_at = k;
        Error e = ix.build_big(t, 0, "A.64X", sorttmp, 230, stopping);
        bool died = fd_dead; fd_die_at = -1; fd_power_cycle();
        ix.release(); t.close(); EQ(t.open("A.DBF"), OK); attach();
        if (ix.load(t, "A.64X") == OK) in_order(0, 60);       // never a wrong one
        else CHECK(e != OK);
        ix.release(); fk_setnam("S0:*.64X"); fk_open(9, 8, 15); fk_close(9); t.close(); t.open("A.DBF");
        if (!died) break;
    }
    CHECK(moments > 20);
    SECTION("reading ahead");
    for (byte p = 0; p < 3; p++) {
        SECTION("reading ahead");
        table(199); fd_can_p = p == 1; t.close(); EQ(t.open("A.DBF"), OK); EQ(t.fast_seek(), p == 1); attach(); CHECK(!t.cached());
        if (p == 2) t.attach_work_buffer(work, 120);              // room for one or two
        const char* d = fd_find("A.DBF")->data + 225;
        for (unsigned i = 0; i < 700; i++) {
            check_info = i;
            unsigned r = i < 199 ? i : i < 398 ? 397 - i : rand_(199);
            EQ(t.read_record(r), OK); CHECK(!memcmp(t.rec_buf, d + r * RL, RL));
        }
        SECTION("with changes in the same memory");
        for (byte i = 0; i < 18; i++) {
            unsigned r = rand_(199); t.read_record(r); t.rec_buf[42] = '#'; t.rec_buf[43] = '0' + i;
            if (t.write_record() != OK) { t.invalidate(); break; }
            for (byte k = 0; k < 20; k++) { unsigned q = k & 1 ? rand_(199) : r + k < 199 ? r + k : k; check_info = q; t.read_record(q); if (t.rec_buf[42] != '#') CHECK(!memcmp(t.rec_buf, d + q * RL, RL)); else CHECK(!memcmp(t.rec_buf, d + q * RL, 42)); }
            t.read_record(r); EQ(t.rec_buf[43], '0' + i);
        }
        SECTION("after an unreadable place"); t.close(); t.open("A.DBF"); attach(); fd_bad_file = "A.DBF"; fd_bad_at = 225 + 100 * RL + 5;
        for (byte r = 90; r < 100; r++) { check_info = r; EQ(t.read_record(r), OK); CHECK(!memcmp(t.rec_buf, d + r * RL, RL)); }
        EQ(t.read_record(100), ERR_FILE); EQ(t.read_record(99), OK); EQ(t.read_record(20), OK); CHECK(!memcmp(t.rec_buf, d + 20 * RL, RL)); fd_bad_file = nullptr;
        t.close();
    }
    EQ(fd_open_channels(), 0);
    return finish(HANGS);
}
