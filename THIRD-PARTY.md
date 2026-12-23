# Work by others in C64 BASE

C64 BASE itself, with the soft80 and dbf libraries, is under the MIT license
(see `LICENSE`).

## Font: cc65 soft80 charset (zlib license)

The letters, digits and punctuation in `tools/mkfont.py` and
`lib/soft80/soft80_font.h` come from the "soft80" character set of
[cc65](https://github.com/cc65/cc65), by Groepaz/Hitmen. They were converted to
another layout, and the other glyphs were added: this is an altered version.

> This software is provided 'as-is', without any express or implied warranty.
> In no event will the authors be held liable for any damages arising from
> the use of this software.
>
> Permission is granted to anyone to use this software for any purpose,
> including commercial applications, and to alter it and redistribute it
> freely, subject to the following restrictions:
>
> 1. The origin of this software must not be misrepresented; you must not
>    claim that you wrote the original software. If you use this software in
>    a product, an acknowledgment in the product documentation would be
>    appreciated but is not required.
> 2. Altered source versions must be plainly marked as such, and must not
>    be misrepresented as being the original software.
> 3. This notice may not be removed or altered from any source distribution.

## Ready-to-run files: Oscar64 (GNU GPL version 3)

The program files (`.prg`, and the `.d64`, `.d81` and `.zip` made from them) are built
with [Oscar64](https://github.com/drmortalwombat/oscar64), which copies parts of
its runtime library into them. Oscar64 is under the GNU GPL version 3 and we
know of no exception for that library, so the ready-to-run files are distributed
under the GPL version 3 (`licenses/GPL-3.0.txt`). Their complete source is this
project, at the version shown on the start screen, plus Oscar64 itself.

This doesn't change the MIT license of the source code.
