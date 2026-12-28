# Data formats

Offsets are bytes into the 8 MB dump. Values are little-endian; sizes inside archives are in 16-bit words.

| Range | Content |
|---|---|
| `000000`-`06DFFF` | `GP-SPIF-HEADER`, program, tables |
| `06E000`, `06F000` | two copies of the save, 4 KB each, signature `*.Tapi`. Word 3 volume, 4 brightness, 5 birthday (day of the year), 6 points |
| `070000`-`60BB96` | `GARC` archive with all graphics and sound |
| to the end | erased (`FF`) |

**GARC**: `"GARC"`, u32 header length in words, u16 count, then `count` x {u32 size, u32 offset}. Offsets count from the
end of the header. Archives nest; the tree has 1011 leaves.

**Palette**: u16 count, then RGB555 colours. Colour 0 is transparent.
**Map**: u16 width, u16 height, cells. Cell 0 is empty, cell n is tile n-1.
**Tiles**: packed pixels, most significant first, 2, 4, 6 or 8 bits.
**Sprite**: u16 frame count, u32 offset per frame (from word 1), then parts of {u32 tile, s16 x, s16 y, u16 attributes}.
Tile numbers count 8 words. Attribute bits: 0-1 depth, 2-3 flip, 4-5 width, 6-7 height (8 << n), 15 last part.

**SPF2ALP sound**: 20-word header (word 8 sample rate, 10-11 length), then ADPCM blocks: a header word (bits 13-9 sample
count - 1, bits 8-4 filter, bits 3-0 shift) and 4-bit samples, low nibble first. `FFFF` in header position ends the clip.
All 62 clips decode to exactly their declared length.

**Shared tile blob** (leaf 0.0), in 8-word units: characters 0, names `D600`, portraits `EC92`, large drinks `173FE`,
drinks `1DEDE`, drink names `1FB5E`. The last three also appear in a firmware table at `06ABE6`.
The firmware's recipe and unlock tables lie just before it, and strings of a factory test menu after it.

## Extraction coverage

`tools/extract.py` writes PNG, WAV and `catalogue.csv`. The `certain` column marks what is not settled:

* 128 sprites in the screen packs are `unresolved`: their tiles are in shared blobs at offsets the firmware
  computes in code. They are listed, not drawn, rather than exported scrambled.
* 107 images use a palette of the right size chosen by proximity (`palette guessed`); colours may be wrong.
* 3 maps and 3 data blocks are not identified.
* There are no font or script files: text is drawn as pictures, and game logic is compiled code.

None of this affects the port, which runs the original drawing code on the original data.
