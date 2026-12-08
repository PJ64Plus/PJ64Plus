Place PNG covers/logos for PJ64Plus here.

The folder holds two sets:
- title_covers: title logos / title covers (TITLE in the toolbar)
- box_covers:   boxes / box art (BOX in the toolbar)

For each set the shell tries these names in order:
1. <CartID>.png (for example NSME.png)
2. <ROM filename without extension>.png (for example Super_Mario_64_(USA).png)
3. the game's good name from the RDB, falling back to the ROM filename
4. the game's database name, if it is not a placeholder
5. the ROM's internal name
6. the ROM filename including its extension

The first match wins. Matching is case-insensitive and forgiving: text inside
(), [] or {} is ignored, punctuation and repeated spaces collapse, a leading
"The" or a leading release number is optional, and word order does not matter.
So No-Intro names work as-is when the ROM filename matches.

If a cover is missing from the selected set, the shell shows a placeholder
letter; it does not silently use the other set. That way TITLE stays real title
art and BOX stays real box art. If you replace or delete box_covers while BOX
is selected, the grid shows placeholders until you add covers again or switch
back to TITLE.

The selected set is remembered in Project64.cfg (Settings\PJ64Plus Cover Style).

The box art in box_covers comes from the RetroArch-Nintendo-64-USA-Box-Art set
(512x374 PNG). Feel free to replace that folder with your own set.

build_all.bat copies this folder automatically to
bin\Release\Config\Covers.

The covers are also available as a separate archive: PJ64Plus-Covers.zip.
See README.md in the source tree; that archive contains the same two folders.
