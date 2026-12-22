// dbftest.h - memory layout for tests of the dbf library alone (no overlays, no screen)
#include "check.h"
#include <dbf/dbf.h>
#include <fake/fakeio.h>
// (a test with big buffers of its own can move the border)
#ifndef TEST_SPLIT
#define TEST_SPLIT 0xb000
#endif
#pragma region(main, 0x0a00, TEST_SPLIT, , , {code, data, bss, heap, stack, dbf_fcode, dbf_fdata, dbf_scode, dbf_sdata})
#pragma section(arena, 0, , , bss)
#pragma region(arena, TEST_SPLIT, 0xfe00, , , {arena})
#pragma stacksize(1024)
#pragma heapsize(0)
using namespace Dbf;
