// fakeio.h - stands in for Oscar64's file library in the unit tests (tests/run.py makes
// the sources include it). The same functions, called fk_... instead of krnio_..., but the "drives"
// are in memory: see fakedrive.cpp. Tests control them with the fd_... functions.

#ifndef C64_KERNALIO_H
#define C64_KERNALIO_H

enum fkerr {
    KRNIO_OK = 0, KRNIO_DIR = 0x01, KRNIO_TIMEOUT = 0x02, KRNIO_SHORT = 0x04,
    KRNIO_LONG = 0x08, KRNIO_VERIFY = 0x10, KRNIO_CHKSUM = 0x20, KRNIO_EOF = 0x40,
    KRNIO_NODEVICE = 0x80
};
extern fkerr fk_pstatus[16];

void     fk_setnam(const char* name);
bool     fk_open(char fnum, char device, char channel);
void     fk_close(char fnum);
fkerr fk_status(void);
bool     fk_chkin(char fnum);
void     fk_clrchn(void);
char     fk_chrin(void);
int      fk_write(char fnum, const char* data, int num);
int      fk_read(char fnum, char* data, int num);

// ---- For the tests ----

struct FakeFile {
    char  name[17];         // "" = free entry
    char  dev;              // 8 or 9
    char  type;             // 'P' or 'S'
    bool  open_w;           // being written; never closed: "WRITE FILE OPEN"
    char* data;
    unsigned len;
};

void      fd_reset(void);                      // empty drives, no faults
void      fd_power_cycle(void);                // on again: nothing open, no faults, same files
FakeFile* fd_find(const char* name, char dev = 8);
FakeFile* fd_put(const char* name, const char* data, unsigned len, char type = 'P');
char      fd_count(void);                      // files on both drives
char      fd_open_channels(void);              // to find channels left open

extern bool     fd_can_p;        // the drive knows the P command (SD2IEC)
extern bool     fd_cbm;          // Commodore disk: block commands work
extern unsigned fd_quota;        // room on the disk, bytes in all files
extern bool     fd_protected;    // write protected
extern long     fd_ops;          // drive operations so far
extern long     fd_die_at;       // at this one the drive is switched off (-1: never)
extern bool     fd_dead;
extern const char* fd_bad_file;  // reading this file ...
extern unsigned fd_bad_at;       // ... stops at this offset
extern bool     fd_bad_quiet;    // as if the file ended there (else 23 READ ERROR)
extern bool     fd_link_broken;  // a block's link was overwritten: a real disk is damaged
extern char     fd_max_open;     // most channels that were open at a time

// The program asked a channel for data that had given its last byte or an error already. A
// 1541 has closed it by then, and the C64 can wait for ever. Every test checks this.
extern unsigned fd_hangs;
// So many files can be open at the same time, besides the command channel
extern char fd_channels;
// A printer (device 4), and what it printed
extern bool fd_printer;
#ifndef FD_PAPER
#define FD_PAPER 10
#endif
extern char fd_paper[FD_PAPER];
extern unsigned fd_paper_n;
extern char fd_more_files;       // so many more FILE00.DBF ... in the directory
#define HANGS fd_hangs

#pragma compile("fakedrive.cpp")
#endif
