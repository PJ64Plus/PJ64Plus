Plaats hier PNG-covers/logo's voor P64Plus.

De map heeft twee sets:
- title_covers: titel-logo's / titelcovers (TITLE in de werkbalk)
- box_covers:   doosjes / box-art (BOX in de werkbalk)

De shell zoekt per set in deze volgorde:
1. <CartID>.png (bijvoorbeeld NSME.png)
2. <ROM-bestandsnaam zonder extensie>.png (bijvoorbeeld Super_Mario_64_(USA).png)

No-Intro-namen werken dus direct als de ROM-bestandsnaam overeenkomt.
Ontbreekt een cover in de gekozen set, dan toont de shell een voorloopletter;
hij pakt niet stiekem de andere set. Zo blijft TITLE echt titelart en BOX echt
box-art.

De gekozen set wordt onthouden in Project64.cfg (Settings\P64Plus Cover Style).

De box-art in box_covers komt uit de RetroArch-Nintendo-64-USA-Box-Art-set
(512x374 PNG). Vervang of verwijder die map gerust als je een eigen set wilt
gebruiken; de shell valt dan terug op title_covers.

build.bat kopieert deze map automatisch naar
Bin\<platform>\Release\Config\Covers.

Alleen de covers zijn er ook als los archief: P64Plus-Covers.zip.
Zie P64PLUS.md; dat archief bevat dezelfde twee mappen.
