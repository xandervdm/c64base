#!/usr/bin/env python3
"""
mkbig.py - writes a big dBASE III test table (big.dbf) for trying out the
large-table support (indexes that don't fit in memory).

Usage:  python3 tools/mkbig.py [records] [file]     (default 5000, data/big.dbf)

Fields: NAME C20 (surname, first name), CITY C14, AMOUNT N8.2, JOINED D8, ACTIVE L.
The names are random but repeatable (fixed seed). Many names occur more than once, some
amounts and dates are empty, and one record in a hundred is marked as deleted.
"""
import random, struct, sys, os, datetime

N = int(sys.argv[1]) if len(sys.argv) > 1 else 5000
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), '..', 'data', 'big.dbf')

SURNAMES = ("Smith Jones Taylor Brown Williams Wilson Johnson Davies Robinson Wright "
            "Thompson Evans Walker White Roberts Green Hall Wood Jackson Clarke Patel "
            "Khan Lewis James Phillips Mason Mitchell Rose Davis Rodriguez Cox Alexander "
            "Garden Campbell Johnston Moore Smyth Oneill Doherty Stewart Quinn Murphy "
            "Graham Mclaughlin Hamilton Murray Hughes Robertson Thomson Scott Macdonald "
            "Reid Clark Ross Young Watson Paterson Morrison Muller Schmidt Schneider "
            "Fischer Weber Meyer Wagner Becker Schulz Hoffmann Koch Bauer Richter Klein "
            "Wolf Schroeder Neumann Schwarz Zimmermann Braun Hofmann Hartmann Lange "
            "Dubois Martin Bernard Petit Durand Leroy Moreau Simon Laurent Lefebvre "
            "Rossi Russo Ferrari Esposito Bianchi Romano Colombo Ricci Marino Greco "
            "Jansen Visser Smit Bakker Dekker Hansen Nielsen Larsen Andersen Pedersen "
            "Novak Horvat Kovac Nagy Szabo Toth Kowalski Nowak Wisniewski Wojcik").split()
FIRST = ("Anna Ben Carl Dora Emil Fay Gus Hana Ivan Jill Kurt Lena Max Nina Otto Pia "
         "Quinn Rosa Sam Tina Udo Vera Walt Xena Yara Zoe Alex Beth Chris Dana Eric "
         "Fiona Greg Holly Ian Jade Karl Lucy Mark Nora Oscar Paula Ray Sara Tom Una "
         "Vic Wendy").split()
CITIES = ("Auckland Wellington Christchurch Hamilton Tauranga Dunedin Nelson Napier "
          "London Manchester Leeds Glasgow Dublin Berlin Hamburg Munich Paris Lyon "
          "Rome Milan Amsterdam Oslo Copenhagen Vienna Zurich Sydney Melbourne Perth "
          "Toronto Vancouver Chicago Boston Seattle Denver").split()

FIELDS = [("NAME", "C", 20, 0), ("CITY", "C", 14, 0), ("AMOUNT", "N", 8, 2), ("JOINED", "D", 8, 0), ("ACTIVE", "L", 1, 0)]

# '<' in the struct formats: low byte first, without gaps. B is 1 byte, H is 2, I is 4, 20x: 20 zeros.
def main():
    # (always the same numbers, so that the table is the same everywhere)
    rnd = random.Random(64)
    rec_len = 1 + sum(f[2] for f in FIELDS)
    hdr_len = 32 + 32 * len(FIELDS) + 1
    today = datetime.date(2026, 12, 21)
    out = bytearray()
    out += struct.pack('<BBBBIHH20x', 0x03, today.year - 1900, today.month, today.day, N, hdr_len, rec_len)
    for name, typ, length, dec in FIELDS:
        out += struct.pack('<11sc4xBB14x', name.encode(), typ.encode(), length, dec)
    out += b'\r'
    start = datetime.date(1982, 1, 1)
    for i in range(N):
        name = f"{rnd.choice(SURNAMES)}, {rnd.choice(FIRST)}"
        city = rnd.choice(CITIES)
        amount = f"{rnd.randint(0, 999999) / 100:8.2f}"
        joined = (start + datetime.timedelta(days=rnd.randint(0, 16000))).strftime('%Y%m%d')
        if i % 97 == 5:
            amount = ' ' * 8
        if i % 89 == 7:
            joined = ' ' * 8
        out += (b'*' if i % 100 == 42 else b' ') + name.ljust(20)[:20].encode() + city.ljust(14)[:14].encode() + amount.encode() + joined.encode() + (b'T' if rnd.random() < 0.7 else b'F')
    out += b'\x1a'
    with open(OUT, 'wb') as f:
        f.write(out)
    print(f"{OUT}: {N} records, {len(out)} bytes")

if __name__ == '__main__':
    main()
