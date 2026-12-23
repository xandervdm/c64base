#!/usr/bin/env python3
"""
mksample.py - writes the sample dBASE III tables (CP437 text) into data/:
  customer.dbf  40 customers (the default table)
  collect.dbf   a C64 hardware/software collection
  games.dbf     64 well-known C64 games

The files are standard dBASE III (version 0x03, no memo), so they can also be
opened by LibreOffice Calc, Excel, dbfread, DBF Viewer, etc. Text is CP437 like
DOS-era dBASE, which is also the character set of the Soft80 font.

Usage: python3 tools/mksample.py [output-folder]
"""
import datetime, os, struct, sys

FIELDS = [  # name, type, length, decimals
    ("LASTNAME",  "C", 16, 0),
    ("FIRSTNAME", "C", 12, 0),
    ("COMPANY",   "C", 24, 0),
    ("CITY",      "C", 14, 0),
    ("COUNTRY",   "C", 12, 0),
    ("PHONE",     "C", 14, 0),
    ("BALANCE",   "N", 10, 2),
    ("SINCE",     "D", 8,  0),
    ("ACTIVE",    "L", 1,  0),
]

ROWS = [
    ("Smith",     "John",     "Smith & Sons Ltd",        "Auckland",     "New Zealand", "09 555 0101",   1250.50, "19840312", True),
    ("Tremblay",  "Marie",    "Boulangerie Tremblay",    "Montreal",     "Canada",      "514 555 0142",   310.00, "19850907", True),
    ("Müller",    "Jürgen",   "Müller Maschinenbau GmbH","München",      "Germany",     "089 555 0177",  9870.25, "19830115", True),
    ("Kowalski",  "Anna",     "Polar Freight",           "Gdansk",       "Poland",      "58 555 0190",     0.00, "19860421", False),
    ("Tanaka",    "Hiroshi",  "Tanaka Electronics",      "Osaka",        "Japan",       "06 555 0123",  4420.00, "19821130", True),
    ("O'Brien",   "Siobhan",  "Emerald Publishing",      "Dublin",       "Ireland",     "01 555 0165",   785.40, "19870602", True),
    ("García",    "José",     "Viñedos García",          "Logroño",      "Spain",       "941 555 012",  2150.75, "19850228", True),
    ("Andersson", "Lars",     "Nordic Timber AB",        "Göteborg",     "Sweden",      "031 555 0188", 6600.00, "19840814", True),
    ("Rossi",     "Giulia",   "Rossi Moda",              "Milano",       "Italy",       "02 555 0133",  1999.99, "19881010", True),
    ("Dubois",    "François", "Café du Marché",          "Lyon",         "France",      "04 555 0156",   420.00, "19861205", True),
    ("Ngata",     "Tama",     "Ngata Fisheries",         "Gisborne",     "New Zealand", "06 555 0109",  3075.00, "19830719", True),
    ("Brown",     "Emily",    "Brown's Bookshop",        "Wellington",   "New Zealand", "04 555 0111",   155.20, "19890103", True),
    ("Wilson",    "Jack",     "Wilson Engineering",      "Christchurch", "New Zealand", "03 555 0172",  8120.00, "19820506", True),
    ("Chen",      "Wei",      "Golden Dragon Imports",   "Sydney",       "Australia",   "02 555 0147",  5430.60, "19870917", True),
    ("Patel",     "Priya",    "Spice Route Traders",     "Melbourne",    "Australia",   "03 555 0119",  2760.00, "19850330", True),
    ("Jones",     "Gareth",   "Valley Wool Co",          "Cardiff",      "UK",          "029 555 0181",  640.00, "19841122", False),
    ("Taylor",    "Sarah",    "Taylor Accountancy",      "London",       "UK",          "020 555 0137", 1500.00, "19860711", True),
    ("Novak",     "Petr",     "Novak Glassworks",        "Praha",        "Czechia",     "2 555 0128",   3300.30, "19880229", True),
    ("Silva",     "Ana",      "Silva Cortiça",           "Porto",        "Portugal",    "22 555 0161",   920.00, "19830908", True),
    ("Johnson",   "Mike",     "Johnson Hardware",        "Denver",       "USA",         "303 555 0193", 4700.00, "19810214", True),
    ("Williams",  "Grace",    "Commodore Users Club",    "Toronto",      "Canada",      "416 555 0164",   64.00, "19820801", True),
    ("Fischer",   "Klaus",    "Fischer Optik",           "Wien",         "Austria",     "1 555 0175",   2210.10, "19870423", True),
    ("Larsen",    "Ingrid",   "Fjord Shipping AS",       "Bergen",       "Norway",      "55 555 0102",  7340.00, "19840105", True),
    ("Virtanen",  "Mikko",    "Sauna Supplies Oy",       "Helsinki",     "Finland",     "09 555 0150",  1180.00, "19860316", True),
    ("De Vries",  "Pieter",   "Tulip Exports BV",        "Amsterdam",   "Netherlands",  "020 555 0186", 3990.90, "19850619", True),
    ("Kim",       "Min-jun",  "Seoul Semiconductor",     "Seoul",        "Korea",       "02 555 0126",  6025.00, "19881128", True),
    ("Murphy",    "Patrick",  "Murphy's Pub",            "Cork",         "Ireland",     "021 555 0143",  275.00, "19890517", True),
    ("Clark",     "Olivia",   "Clark Veterinary",        "Hamilton",     "New Zealand", "07 555 0198",  1640.00, "19830222", True),
    ("Lefèvre",   "Amélie",   "Atelier Lefèvre",         "Paris",        "France",      "01 555 0170",  2880.00, "19870830", True),
    ("Walker",    "Tom",      "Walker Builders",         "Dunedin",      "New Zealand", "03 555 0114",  5150.00, "19820910", True),
    ("Hughes",    "Megan",    "Hughes Dental",           "Brisbane",     "Australia",   "07 555 0159",   890.00, "19860104", True),
    ("Schmidt",   "Helga",    "Schmidt Bäckerei",        "Köln",         "Germany",     "0221 555 01",   430.00, "19840727", True),
    ("Ivanova",   "Elena",    "Volga Trading",           "Riga",         "Latvia",      "67 555 0138",  3600.00, "19881019", True),
    ("Young",     "David",    "Young Software",          "Palmerston N", "New Zealand", "06 555 0166", 12000.00,"19850101", True),
    ("Adams",     "Ruth",     "Adams Florist",           "Nelson",       "New Zealand", "03 555 0107",   210.00, "19890610", True),
    ("Baker",     "Chris",    "Baker Logistics",         "Tauranga",     "New Zealand", "07 555 0184",  4410.00, "19830413", True),
    ("Evans",     "Rhys",     "Evans Plumbing",          "Swansea",      "UK",          "01792 55501",   760.00, "19871203", True),
    ("Hall",      "Lucy",     "Hall Architects",         "Napier",       "New Zealand", "06 555 0129",  2540.00, "19860925", True),
    ("Zhang",     "Li",       "Pacific Tea Company",     "Shanghai",     "China",       "21 555 0153",  3870.00, "19880704", True),
    ("Ahmed",     "Omar",     "Desert Rose Carpets",     "Dubai",        "UAE",         "4 555 0191",   5280.00, "19840918", True),
]
DELETED = {"Kowalski"}   # one deleted record, to show the deletion flag

# ---- COLLECT.DBF: someone's C64 collection -----------------------------------
# Only facts about the owner's own items (bought, paid, condition, location),
# no release dates or other trivia that could be wrong.
COLLECT_FIELDS = [
    ("ITEM",      "C", 30, 0),
    ("KIND",      "C", 10, 0),
    ("MAKER",     "C", 18, 0),
    ("MODEL",     "C", 10, 0),
    ("BOUGHT",    "D", 8,  0),
    ("PAID",      "N", 8,  2),
    ("WORKING",   "L", 1,  0),
    ("BOXED",     "L", 1,  0),
    ("CONDITION", "C", 9,  0),
    ("LOCATION",  "C", 12, 0),
    ("NOTES",     "C", 40, 0),
]
# None in a logical field = unknown ('?')
COLLECT_ROWS = [
    ("Commodore 64 (breadbin)",     "Computer",  "Commodore",          "C64",     "19840615",  299.00, True,  True,  "Good",     "Desk",        "First computer, keys slightly yellow"),
    ("Commodore 64C",               "Computer",  "Commodore",          "C64C",    "20190302",   85.00, True,  False, "Very good","Shelf A",     "Recapped"),
    ("Commodore SX-64",             "Computer",  "Commodore",          "SX-64",   "20210918",  420.00, True,  False, "Fair",     "Shelf A",     "Screen a bit dim"),
    ("1541 disk drive",             "Drive",     "Commodore",          "1541",    "19840615",  349.00, True,  True,  "Good",     "Desk",        "Head aligned 2020"),
    ("1541-II disk drive",          "Drive",     "Commodore",          "1541-II", "20200111",   60.00, True,  False, "Good",     "Shelf B",     "External power supply"),
    ("1571 disk drive",             "Drive",     "Commodore",          "1571",    "20220405",   75.00, False, False, "Poor",     "Repair box",  "Doesn't spin up - check belt"),
    ("1581 disk drive",             "Drive",     "Commodore",          "1581",    "20230820",  140.00, True,  True,  "Very good","Shelf B",     "3.5 inch, 800 KB"),
    ("Datasette",                   "Drive",     "Commodore",          "1530",    "19840615",   69.00, True,  True,  "Good",     "Box 2",       ""),
    ("SD2IEC",                      "Drive",     "",                   "",        "20180727",   35.00, True,  False, "New",      "Desk",        "Most used drive these days"),
    ("1541 Ultimate II+",           "Cartridge", "Gideon's Logic",     "",        "20200915",  160.00, True,  True,  "New",      "Desk",        "REU on, 16 MB"),
    ("Action Replay MK VI",         "Cartridge", "Datel Electronics",  "",        "19890320",   45.00, True,  False, "Good",     "Box 1",       ""),
    ("1764 RAM expansion",          "Cartridge", "Commodore",          "1764",    "20210302",   55.00, None,  False, "Unknown",  "Box 1",       "Untested"),
    ("GeoRAM",                      "Cartridge", "Berkeley Softworks", "",        "20220112",   40.00, True,  False, "Good",     "Box 1",       ""),
    ("1084S monitor",               "Monitor",   "Commodore",          "1084S",   "20171104",   90.00, True,  False, "Good",     "Desk",        "Sharp picture, minor scratch"),
    ("1702 monitor",                "Monitor",   "Commodore",          "1702",    "20190610",   50.00, False, False, "Fair",     "Repair box",  "No colour - check chroma"),
    ("MPS 801 printer",             "Printer",   "Commodore",          "MPS 801", "19850510",  250.00, True,  True,  "Good",     "Box 3",       "Spare ribbon in box"),
    ("1351 mouse",                  "Input",     "Commodore",          "1351",    "20200202",   30.00, True,  True,  "Very good","Desk",        "Works with GEOS"),
    ("QuickShot II joystick",       "Input",     "Spectravideo",       "",        "19840615",   19.95, True,  False, "Fair",     "Box 2",       "Fire button sticks"),
    ("GEOS 2.0",                    "Software",  "Berkeley Softworks", "",        "19880915",   49.00, True,  True,  "Good",     "Shelf C",     "Original disks and manual"),
    ("Programmer's Reference Guide","Book",      "Commodore",          "",        "19841010",   29.95, None,  False, "Worn",     "Shelf C",     "Many notes in the margins"),
    ("Zzap!64 magazines (box)",     "Magazine",  "Newsfield",          "",        "19850101",    0.00, None,  False, "Mixed",    "Box 4",       "About 40 issues"),
]
COLLECT_DELETED = {"1702 monitor"}   # sold, marked as deleted

# ---- GAMES.DBF: well-known C64 games --------------------------------------------
# Our own choice and our own genres; year and publisher of the C64 version were checked with
# lists on Wikipedia, c64-wiki.de and ready64.org. Nothing here comes from GameBase64: that may
# not be used without the written permission of its makers.
# 64 records, so that the table fits in the C64's memory with its index.
# OWNED, RATING and NOTES are empty, for the owner of the table to fill in.
GAMES_FIELDS = [
    ("TITLE",     "C", 29, 0),
    ("YEAR",      "N", 4,  0),
    ("PUBLISHER", "C", 19, 0),
    ("GENRE",     "C", 12, 0),
    ("OWNED",     "L", 1,  0),
    ("RATING",    "N", 2,  0),
    ("NOTES",     "C", 16, 0),
]
GAMES = [
    ('Archon', 1983, 'Electronic Arts', 'Strategy'),
    ('Arkanoid', 1987, 'Imagine', 'Action'),
    ('Armalyte', 1988, 'Thalamus', 'Shooter'),
    ('Barbarian', 1987, 'Palace Software', 'Fighting'),
    ('Boulder Dash', 1984, 'First Star Software', 'Puzzle'),
    ('Bruce Lee', 1984, 'Datasoft', 'Platform'),
    ('Bubble Bobble', 1987, 'Firebird', 'Platform'),
    ('Buggy Boy', 1987, 'Elite', 'Racing'),
    ('California Games', 1987, 'Epyx', 'Sports'),
    ('Commando', 1985, 'Elite', 'Shooter'),
    ('Creatures', 1990, 'Thalamus', 'Platform'),
    ('Cybernoid', 1988, 'Hewson', 'Shooter'),
    ('Defender of the Crown', 1987, 'Cinemaware', 'Strategy'),
    ('Elite', 1985, 'Firebird', 'Simulation'),
    ('Forbidden Forest', 1983, 'Cosmi', 'Shooter'),
    ('Fort Apocalypse', 1982, 'Synapse Software', 'Shooter'),
    ('Ghostbusters', 1984, 'Activision', 'Action'),
    ("Ghosts 'n Goblins", 1986, 'Elite', 'Platform'),
    ('Green Beret', 1986, 'Imagine', 'Action'),
    ('H.E.R.O.', 1984, 'Activision', 'Platform'),
    ('Head over Heels', 1987, 'Ocean', 'Puzzle'),
    ('Hyper Sports', 1985, 'Imagine', 'Sports'),
    ('IK+', 1987, 'System 3', 'Fighting'),
    ('Impossible Mission', 1984, 'Epyx', 'Platform'),
    ('International Karate', 1986, 'System 3', 'Fighting'),
    ('Jumpman', 1983, 'Epyx', 'Platform'),
    ('Laser Squad', 1989, 'Blade Software', 'Strategy'),
    ('Last Ninja 2', 1988, 'System 3', 'Adventure'),
    ('Lazy Jones', 1984, 'Terminal Software', 'Platform'),
    ('Lemmings', 1994, 'Psygnosis', 'Puzzle'),
    ('Little Computer People', 1985, 'Activision', 'Simulation'),
    ('Lode Runner', 1983, 'Broderbund', 'Platform'),
    ('M.U.L.E.', 1983, 'Electronic Arts', 'Strategy'),
    ('Maniac Mansion', 1987, 'Lucasfilm Games', 'Adventure'),
    ('Mayhem in Monsterland', 1993, 'Apex', 'Platform'),
    ('Mercenary', 1985, 'Novagen', 'Adventure'),
    ('MicroProse Soccer', 1988, 'MicroProse', 'Sports'),
    ("Montezuma's Revenge", 1984, 'Parker Brothers', 'Platform'),
    ('Nebulus', 1987, 'Hewson', 'Platform'),
    ('Paradroid', 1985, 'Hewson', 'Shooter'),
    ('Pirates!', 1987, 'MicroProse', 'Strategy'),
    ('Pitstop II', 1984, 'Epyx', 'Racing'),
    ('Pool of Radiance', 1988, 'SSI', 'Role playing'),
    ('Project Firestart', 1989, 'Electronic Arts', 'Adventure'),
    ('R-Type', 1988, 'Electric Dreams', 'Shooter'),
    ('Raid on Bungeling Bay', 1984, 'Broderbund', 'Shooter'),
    ('Raid over Moscow', 1984, 'Access Software', 'Shooter'),
    ('Rainbow Islands', 1990, 'Ocean', 'Platform'),
    ('Rick Dangerous', 1989, 'Firebird', 'Platform'),
    ('Spy vs Spy', 1984, 'First Star Software', 'Strategy'),
    ('Stunt Car Racer', 1989, 'MicroStyle', 'Racing'),
    ('Summer Games', 1984, 'Epyx', 'Sports'),
    ("The Bard's Tale", 1985, 'Electronic Arts', 'Role playing'),
    ('The Great Giana Sisters', 1987, 'Rainbow Arts', 'Platform'),
    ('The Last Ninja', 1987, 'System 3', 'Adventure'),
    ('The Sentinel', 1986, 'Firebird', 'Puzzle'),
    ('The Way of the Exploding Fist', 1985, 'Melbourne House', 'Fighting'),
    ('Turrican', 1990, 'Rainbow Arts', 'Shooter'),
    ('Turrican II', 1991, 'Rainbow Arts', 'Shooter'),
    ('Uridium', 1986, 'Hewson', 'Shooter'),
    ('Wasteland', 1988, 'Electronic Arts', 'Role playing'),
    ('Winter Games', 1985, 'Epyx', 'Sports'),
    ('Wizball', 1987, 'Ocean', 'Shooter'),
    ('Zak McKracken', 1988, 'Lucasfilm Games', 'Adventure'),
]
GAMES_ROWS = [(*g, None, None, "") for g in GAMES]

TABLES = {
    "customer.dbf": (FIELDS, ROWS, DELETED, 0),
    "collect.dbf":  (COLLECT_FIELDS, COLLECT_ROWS, COLLECT_DELETED, 0),
    "games.dbf":    (GAMES_FIELDS, GAMES_ROWS, set(), 0),
}


def fmt(value, ftype, length, dec):
    if ftype == "C":
        b = value.encode("cp437")[:length]
        return b + b" " * (length - len(b))
    if ftype == "N" and value is None:
        return b" " * length
    if ftype == "N":
        s = f"{value:.{dec}f}" if dec else str(int(value))
        return s.rjust(length).encode("ascii")
    if ftype == "D":
        return value.encode("ascii")
    if ftype == "L":
        return b"?" if value is None else (b"T" if value else b"F")
    raise ValueError(ftype)


def write_table(path, fields, rows, deleted, key_col):
    rec_len = 1 + sum(f[2] for f in fields)
    hdr_len = 32 + 32 * len(fields) + 1
    today = datetime.date.today()

    data = bytearray()
    data += struct.pack("<BBBBIHH", 0x03, today.year - 1900, today.month, today.day,
                        len(rows), hdr_len, rec_len)
    data += bytes(17) + bytes([0x01]) + bytes(2)          # byte 29 = 0x01: code page 437
    for name, ftype, length, dec in fields:
        data += name.encode("ascii").ljust(11, b"\0") + ftype.encode() + bytes(4)
        data += bytes([length, dec]) + bytes(14)
    data += b"\r"
    for row in rows:
        data += b"*" if row[key_col] in deleted else b" "
        for value, (name, ftype, length, dec) in zip(row, fields):
            data += fmt(value, ftype, length, dec)
    data += b"\x1a"                                         # end-of-file marker

    with open(path, "wb") as f:
        f.write(data)
    print(f"wrote {os.path.normpath(path)}: {len(rows)} records of {rec_len} bytes")


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "data")
    os.makedirs(out, exist_ok=True)
    for name, (fields, rows, deleted, key_col) in TABLES.items():
        write_table(os.path.join(out, name), fields, rows, deleted, key_col)


if __name__ == "__main__":
    main()
