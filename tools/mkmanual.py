#!/usr/bin/env python3
"""mkmanual.py - makes docs/C64-BASE-Manual.pdf from MANUAL.md.
Needs pandoc and Google Chrome (or Chromium)."""
import os, re, shutil, subprocess, sys
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

# The looks of the printed page
CSS = """
@page { size: A4; margin: 18mm 18mm 20mm; }
body { font: 10.5pt/1.45 Helvetica, Arial, sans-serif; color: #1a1a1a; }
h1 { font-size: 26pt; color: #2a35c9; margin: 0; }
h2 { font-size: 17pt; color: #2a35c9; border-bottom: 2px solid #2a35c9; margin-top: 26pt; break-after: avoid; }
h2:first-of-type { break-before: page; }
h3 { font-size: 12.5pt; margin-top: 16pt; break-after: avoid; }
p, li { orphans: 3; widows: 3; }
p:has(+ figure), p:has(+ pre), p:has(+ p > img) { break-after: avoid; }
img { display: block; width: 125mm; margin: 8pt auto; border: 1px solid #888; image-rendering: pixelated; break-inside: avoid; }
figure { margin: 0; break-inside: avoid; } figcaption { display: none; }
table { border-collapse: collapse; margin: 8pt 0; width: 100% !important; }
col { width: auto !important; }
td, th { border-bottom: 1px solid #ccc; padding: 3pt 10pt 3pt 0; vertical-align: top; text-align: left; }
th:empty { padding: 0; border: 0; } tr { break-inside: avoid; }
code { font: 9.5pt Menlo, "DejaVu Sans Mono", monospace; background: #eef0ff; padding: 0 2pt; }
td:first-child code { white-space: nowrap; }
pre { background: #eef0ff; padding: 7pt 10pt; break-inside: avoid; } pre code { padding: 0; }
blockquote { border-left: 4px solid #e8b800; background: #fffbe8; margin: 10pt 0; padding: 4pt 12pt; }
a { color: #2a35c9; text-decoration: none; } hr { border: 0; border-top: 1px solid #ccc; }
"""

# Markdown -> HTML (pandoc) -> PDF (Chrome's "print")
browsers = ['google-chrome', 'chromium', 'chromium-browser',
            '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome']
chrome = next((p for p in map(shutil.which, browsers) if p), None)
if not chrome or not shutil.which('pandoc'):
    sys.exit('needs pandoc and Google Chrome')

body = subprocess.run(['pandoc', '-f', 'gfm', '-t', 'html', 'MANUAL.md'],
                      check=True, capture_output=True, text=True).stdout
os.makedirs('build', exist_ok=True)
page = 'manual_print.html'                    # here, so that the picture links work
open(page, 'w', encoding='utf-8').write(
    '<!DOCTYPE html><html lang="en"><meta charset="utf-8"><title>C64 BASE user manual</title>'
    '<style>%s</style>%s</html>' % (CSS, body))
try:
    subprocess.run([chrome, '--headless', '--no-sandbox', '--disable-gpu', '--no-pdf-header-footer',
                    '--print-to-pdf=docs/C64-BASE-Manual.pdf', 'file://' + os.path.abspath(page)],
                   check=True, capture_output=True)
finally:
    os.remove(page)
print('made docs/C64-BASE-Manual.pdf')
