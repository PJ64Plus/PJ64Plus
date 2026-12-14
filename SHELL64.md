# Shell64

Shell64 is de enige ROM-browser in Project64. De oude `SysListView32`-lijst,
de classic-weergave en alle schakelaars zijn verwijderd.

## Gedrag

- De shell start met een standaard clientgrootte van 1170x702 (logisch, DPI-schaalbaar); precies genoeg voor twee rijen van vijf grid-tegels.
- Bij het laden van een game past de GFX-plugin het venster zelf aan; de shell stuurt die resolutie niet aan.
- Na afsluiten van een game gaat het venster terug naar 1170x702, of naar gemaximaliseerd als het voor de game gemaximaliseerd was. Dit werkt ook via `End Emulation` en `F12`.
- De shell verschijnt automatisch zodat er geen game draait.
- Tijdens een game is de shell verborgen en wordt het beeld door de video-plugin getekend.
- Na afsluiten van een game komt de shell automatisch terug.
- Er is geen F9/Escape-omschakelaar en geen instelling meer voor de oude browser.
- De gekozen weergave (grid/tabel), het regiofilter en de sectie (`Library`/`Recent`) worden onthouden in `Project64.cfg`.

## Weergaven

- **Tabel**: kolommen `Game | ID | Region | Version | Status | Genre | Players | File`. De regiocel toont de code en een kleine GDI-vlag; de versie komt uit `(V1.x)` of de ROM-header (`M4`/`M5` blijven revisiemarkers).
- **Grid**: de tegels met covers.
- Schakelen kan met de icoonknoppen voor `Tabel` / `Grid` in de topbar, met `Tab` of met `Y` op de gamepad.
- Beide weergaven gebruiken dezelfde gefilterde en gesorteerde ROM-lijst en dezelfde selectie.
- Klik op een kolomkop om te sorteren; nogmaals klikken keert de richting om. Actieve kolom en richting worden met een teal pijl getoond.

## Zoeken

- Klik op het zoekveld of druk op `/` om te typen.
- Het filter werkt op titel, bestandsnaam, volledig pad, interne naam, CartID, status, genre, developer, versie en regio (code én naam).
- Zoeken werkt altijd samen met het actieve regiofilter: alleen ROM's die aan beide voldoen worden getoond.
- `Backspace` verwijdert tekens. Klik op de `X` in het zoekveld om direct te wissen; `Esc` wist het zoekfilter en sluit het zoekveld.
- Zolang het zoekveld actief is, worden menu-accelerators niet verwerkt, zodat typen geen sneltoets activeert.

## Regiofilter

- De segmented control `ALL | EU | USA | JAPAN` staat tussen `Grid` en het zoekveld.
- De regio komt uit de bestandsnaam (`(E)/(EU)`, `(U)/(USA)`, `(J)`), met de ROM-header als fallback. Onbekende regio's worden alleen bij `ALL` getoond.
- `ALL` is de reset; het wissen van de zoektekst laat de gekozen regio staan.

## Bediening

- Toetsenbord: pijltjes, Home/End, PageUp/PageDown, Enter om te starten.
- Muis: klik om te selecteren, dubbelklik om te starten, scrollwiel scrollt.
- Gamepad (XInput): D-pad navigeert, **A** of **Start** start een ROM, **Y** wisselt van weergave, **B** activeert het zoekveld en **Back** wist het filter.

## Theme

De shell, menubalk, popupmenu's, statusbalk en Windows-titelbalk gebruiken
dezelfde donkere kleuren met een teal accent: donker blauwgrijs (`#151D23`),
een diepere achtergrond (`#0B0F13`) en `#35BDA9` voor actieve elementen.
Menubalk, popupmenu's en statusbalk zijn een tint donkerder (`#10161B`).
Hover- en selectievlakken in de shell en de menubalk gebruiken `#202B34`.

## Venster en fullscreen

Tijdens een spel in een gewoon venster blijft de Shell64-menubalk zichtbaar en
klikbaar. Het venster reserveert daarvoor ruimte boven het spelbeeld, zodat de
menubalk het spel nooit overlapt. In fullscreen wordt de menubalk verborgen.

Maximaliseren tijdens een spel laat het beeld het beschikbare venster vullen
met behoud van de aspect ratio uit de graphics-instellingen. Start een spel
terwijl het shell-venster al gemaximaliseerd is, dan blijft het gemaximaliseerd:
de game vult direct de bestaande clientruimte zonder eerst naar de windowed-maat
terug te springen. Bij terugkeren naar een gewoon venster herstelt Shell64 de
ingestelde windowed-resolutie; de menubalk en statusbalk blijven daarbij op hun
plaats.

## Iconen

De shell gebruikt Lucide-iconen (`search`, `list`, `library`, `history`, `x`,
`star` en `file`) als 32-bpp ICO-resources, in een teal en een gedempte variant.
Ze worden met `DrawIconEx` getekend in het zoekveld, de `Tabel`/`Grid`-knop, de
sidebar, de favorieten en de playtime-/bestandskolom. De cover-style-knoppen
hebben eigen `title`/`box`-iconen en de compatibiliteitsstatus gebruikt eigen
badges. De menubalk gebruikt daarnaast eenvoudige, Lucide-achtige iconen voor
`File`, `System`, `Options`, `Debugger` en `Help`. De menubalk is 40 px hoog
(software-schaalbaar via DPI) en de iconen zijn 20 px. Er zijn geen game-,
platform- of merkgebonden iconen.

Lucide is ISC-licentie; `search` en `x` zijn daarnaast afgeleid van Feather
(MIT). De volledige licentietekst staat in
`Source/Project64/UserInterface/Icons/LICENSE-Lucide.txt`.

## Covers

De beta-source bevat twee sets PNG-covers onder `Config\Covers\`, met
No-Intro-bestandsnamen:

```text
Config\Covers\title_covers\   titel-logo's / titelcovers
Config\Covers\box_covers\     doosjes / box-art
```

De ontwikkelbuild leest de covers rechtstreeks uit `Config\Covers` in de
repository; `Bin\<platform>\Release\Config\Project64.cfg` verwijst daarvoor
terug naar de repo-`Config`. Een release-ZIP bevat alleen
`Config\Covers\README.txt`, geen cover-art: gebruikers zetten hun eigen
`title_covers`/`box_covers` in de draagbare map.

In de werkbalk kies je met **TITLE** of **BOX** welke set de tegels gebruiken;
de keuze wordt onthouden in `Project64.cfg`. Ontbreekt een cover in de gekozen
set, dan toont de tegel een voorloopletter; er wordt niet teruggevallen op de
andere set, zodat titelart en box-art nooit door elkaar staan. Voorbeeld:
`NSME.png` of `Super_Mario_64.png`. Covers worden aspect-ratio-behoudend en
met halftone-filtering geschaald.
`Config\Covers\convert-to-argb.ps1` zet nieuwe palet-PNG's om naar 32-bit
ARGB; een eventuele backup komt dan in `Config\Covers\_original` terecht. De
lookup gebruikt de ROM-bestandsnaam als cachekey, zodat een romhack met
dezelfde CartID niet de cover van het origineel erft. Zie ook
`Config\Covers\README.txt`.

Bij het openen van de shell start één achtergrondthread die eerst de cache
inleest en daarna alle covers decodeert. De UI-thread decodeert daardoor niet
meer tijdens elke paint bij het scrollen, en het venster opent niet pas nadat
~100 MB aan cache is gelezen. Alleen een preview op twee keer het grootste
tegelformaat wordt in het geheugen gehouden en weggeschreven naar
`Config\Covers.title.cache` of `Config\Covers.box.cache`; de originele PNG's
blijven onaangeraakt. Elke set heeft dus een eigen cache: wisselen is snel en
er staat nooit meer dan één set previews in het geheugen, maar op schijf kost
elke set ongeveer evenveel als de bron-PNG's aan previewdata. De cache bevat
een versienummer, het aantal opgeslagen previews en het aantal plus de laatste
schrijftijd van `*.png` in beide sets, en wordt bij een wijziging automatisch
opnieuw opgebouwd. Een nieuwe of gewijzigde PNG wordt dus bij de volgende start
opgemerkt; tijdens een draaiende sessie kan daarvoor een herstart nodig zijn.
Beide caches zijn te wissen met `clean.bat`, of door
`Config\Covers.title.cache`, `Config\Covers.box.cache` en hun `.tmp`-bestanden
handmatig te verwijderen; dat raakt de PNG's nooit. Een PNG die alleen van
naam verandert, valt niet altijd op omdat het aantal en de schrijftijd gelijk
blijven; wis de cache dan handmatig. Doordat de preview al op de uiteindelijke
weergavegrootte is voorbereid, is het resultaat scherper dan de eerdere
halftone-schaal van de volledige afbeelding.

## Bouwen (vanuit een git clone)

Een gewone clone is genoeg; er zijn geen submodules:

```bat
git clone https://github.com/<owner>/<repo>.git P64Plus
cd P64Plus
build_source.bat
```

`build_source.bat` bouwt Release met alle plugins en maakt daarna per platform
een draagbare ZIP in `Package\`. Zonder argument doet het zowel Win32 als x64;
met `Win32` of `x64` bouw je één platform. `-nopackage` slaat de ZIP over en
`-installer` bouwt de Inno Setup-installer mee (alleen Win32; staat standaard
uit tot de antivirussoftware hem goedkeurt). `-help` toont alle opties.

```bat
build_source.bat Win32
build_source.bat x64
build_source.bat Win32 -nopackage
```

Vereisten: Visual Studio of de Build Tools met de workload
`Desktop development with C++` en de Windows 10/11 SDK. Het script zoekt
MSBuild via `vswhere`. Git is niet nodig om te bouwen: de broncode van GLideN64
en SDL zit in de repository, dus een gedownloade zip (zonder `.git`) bouwt ook.
Zonder Git-worktree gebruikt de build een fallback-versie in de venstertitel.

De build is standaard serieel (`/m:1`, met parallelle compilatie binnen een
project). De uitvoer staat in `Bin\Win32\Release\PJ64Plus.exe` en
`Bin\x64\Release\Project64.exe`.

Is een build afgebroken of blijven er oude objectbestanden staan, gebruik dan
`clean.bat`. Dat verwijdert de MSBuild-tussenmappen (`build`, `.vs`, `ipch`),
de pakket-staging in `Package`, de gegenereerde EXE's, DLL's en symbolen in
`Bin\<platform>\<config>`, de opnieuw gebouwde plugins en de runtime-caches.
Je configuratie, covers, saves, logs, screenshots, textures en scripts blijven
staan, net als de meegeleverde vooraf gebouwde Jabo-plugins. Sluit PJ64Plus of
Project64 wel eerst af; het script weigert te draaien zolang dat proces open is.

```bat
clean.bat
build_source.bat
```

## Draagbare map en ZIP

`Bin\<platform>\Release` is de ontwikkeluitvoer. De `Config\Project64.cfg` daar
verwijst voor het gemak terug naar de `Config`-map in de repository; daarom
staan ontwikkelcaches en instellingen tijdens het programmeren nog in de
source-map. Dat is bewust: je hoeft dan niet bij elke build je eigen
instellingen en covers te kopiëren.

Voor distributeurs maakt `build_source.bat` een losstaande map
`Package\PJ64Plus-<platform>` met de EXE, `Config`, `Plugin`, `Lang`,
`licenses`, `Scripts` en lege `Save`/`Logs`/`Screenshots`/`Textures`-mappen.
De map krijgt geen `Project64.cfg`, `Project64.rdn`, caches of notities mee;
bij de eerste start maakt Shell64 de configuratie zelf aan. Alle instellingen,
covers en caches komen daardoor in `Config` van die draagbare map terecht, niet
in de repository. Cover-art wordt niet meegeleverd, alleen
`Config\Covers\README.txt`; de PNG-sets zet de gebruiker er zelf in.

De ZIP heet `Package\PJ64Plus-<platform>_v<versie>.zip` en kan direct naar
iemand anders worden gestuurd. Zip je handmatig, pak dan de inhoud van de
losstaande map in, niet de `Bin`-map.

## Licenties

Shell64/Project64 valt onder de GNU GPL v2 (`license.md`). De ingebouwde
GLideN64-plugin is ook GPLv2 en wordt door dit project aangepast; de vendored
revisie en de lokale wijzigingen staan in `Source\GLideN64\VENDORED.md`. SDL
valt onder de zlib-licentie.

`build_source.bat` neemt de licentiebestanden mee naar `licenses\` in de
draagbare map en de ZIP, samen met een korte bronverwijzing. Deel je een ZIP met iemand
anders, zorg dan dat de bijbehorende broncode van de meegeleverde binaries
beschikbaar is; de GPLv2 vraagt dat bij verspreiding.

## Revertpunt

Revertpunt vóór de GUI-wijzigingen: tag `pre-xbox-shell` / commit `06eb2af7f`.
De tagnaam is historisch en blijft ongewijzigd; de huidige naam is Shell64.
Een kopie van de source vóór de themawijzigingen staat in `D:\AI\projects\project64_source`.
