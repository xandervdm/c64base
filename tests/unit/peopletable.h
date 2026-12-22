// peopletable.h - 40 records with a memo field in the middle, for the tests of the main program.
//   NAME C 10 ("NAME07"), MEMO M 10, AMT N 7,2, DAY D, OK L     (36 bytes)
static const MF pf[] = {{"NAME", 'C', 10, 0}, {"MEMO", 'M', 10, 0}, {"AMT", 'N', 7, 2}, {"DAY", 'D', 8, 0}, {"OK", 'L', 1, 0}};
static char pr[40];
static const char* person(byte i) {                 // names run backwards: 39, 38, ...
    memset(pr, ' ', 37); pr[37] = 0;
    byte k = 39 - i;
    memcpy(pr + 1, "Name", 4); pr[5] = '0' + k / 10; pr[6] = '0' + k % 10;
    pr[23] = i < 10 ? ' ' : '0' + i / 10; pr[24] = '0' + i % 10; pr[25] = '.'; pr[26] = '5'; pr[27] = '0';
    if (i % 3 == 0) pr[i < 10 ? 23 : 22] = '-';
    memcpy(pr + 28, "19900101", 8); pr[31] = '0' + i / 10; pr[33] = '1' + i % 9;
    pr[36] = i & 1 ? 'T' : 'F';
    return pr;
}
static void people(const char* name, byte n) {
    m_begin(pf, 5, n);
    for (byte i = 0; i < n; i++) m_put(person(i), 37);
    m_end(name);
}
