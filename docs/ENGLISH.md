# English translation

The toy has no font and no text: every word is a picture. Each one is redrawn in English at the same place, with the same size,
colour depth and palette, so the original program needs no change.

* `tools/english/english.py`: the 106 character, 58 drink and 27 ingredient names, and the addresses of the other labels.
* `tools/english/labels.py`: buttons, banners, how-to-play cards, backgrounds and the title.
* `tools/english/glyphs.swift`: turns Cherry Bomb One (`data/font`, SIL Open Font License) into bitmaps. macOS only.
* `make english ROM=dump.ic2` writes `data/english.bin`, the list of changed words, and pictures to check in `build_host/english`.
  A few backgrounds are repaired with pieces of their own pattern.
  The build puts that file in the program. It is used only if the words it replaces match the dump.

Choices made:

* "Tapi-chan" stays, as the character's name. "Mazemaze Mix!" stays in the title.
* Shortened to fit: "Today's date?", "Time now?", "Your birthday?", and "SP" for the Special rank.
* わたあめ Cotton Candy, サイダー Soda, アラザン Sugar Pearls, はたらく Work, そざい Ingredients, てるてるぼうず Teru Teru.
* いぬ ワオン is taken as a dog named Waon.

Not translated: the volume, brightness, date and time titles in the settings and the low-battery screen, which 3DS mode does not show.
