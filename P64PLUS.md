# P64Plus

P64Plus is de enige ROM-browser in Project64. De oude `SysListView32`-lijst,
de classic-weergave en alle schakelaars zijn verwijderd.

## Gedrag

- De shell start met een standaard clientgrootte van 1170x702 (logisch, DPI-schaalbaar); precies genoeg voor twee rijen van vijf grid-tegels.
- Bij het laden van een game past de GFX-plugin het venster zelf aan; de shell stuurt die resolutie niet aan.
- Na afsluiten van een game gaat het venster terug naar 1170x702, of naar gemaximaliseerd als het voor de game gemaximaliseerd was. Dit werkt ook via `End Emulation` en `F12`.
- De shell verschijnt automatisch zodat er geen game draait.
- Tijdens een game is de shell verborgen en wordt het beeld door de video-plugin getekend.
- Na afsluiten van een game komt de shell automatisch terug.
- Er is geen F9/Escape-omschakelaar en geen instelling meer voor de oude browser.
- De gekozen weergave (grid/tabel), het regiofilter en de sectie (`Library`/`Recent`/`Favorites`) worden onthouden in `Project64.cfg`.

## Weergaven

- **Tabel**: kolommen `Game | Version | Region | Genre | Players | Status | ID | Filename | Fav`. De regiocel toont de code en een kleine GDI-vlag; de versie komt uit `(V1.x)` of de ROM-header (`M4`/`M5` blijven revisiemarkers).
- De statuskolom toont alleen een icoon: vinkje (compatible), oranje driehoek (issues), rode cirkel met X (niet ondersteund) of grijze cirkel met vraagteken (onbekend). Na één seconde hover verschijnt de volledige statustekst als tooltip; in de grid gebeurt dat ook op het statusicoon in de metadata.
- **Grid**: de tegels met covers.
- Schakelen kan met de icoonknoppen voor `Tabel` / `Grid` in de topbar, met `Tab` of met `Y` op de gamepad.
- Beide weergaven gebruiken dezelfde gefilterde en gesorteerde ROM-lijst en dezelfde selectie.
- Klik op een kolomkop om te sorteren; nogmaals klikken keert de richting om. Actieve kolom en richting worden met een teal pijl getoond.

## Favorieten

- Naast `Library` en `Recent` staat de tab `Favorites`.
- In de tabel heeft de laatste kolom (`Fav`) een ster in een vierkant; in de grid staat diezelfde knop rechts naast de gametitel.
- Een lege grijze ster voegt de ROM toe aan de favorieten; een gevulde teal ster verwijdert hem weer. De keuze wordt direct bewaard in `Project64.cfg`.
- Een klik op de ster selecteert of start de ROM niet.
- Klik op de kop `Fav` om op favoriet te sorteren; nogmaals klikken keert de volgorde om.
- De tab `Favorites` toont alleen de gemarkeerde ROM's en volgt het actieve regiofilter en de zoektekst.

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

Tijdens een spel in een gewoon venster blijft de P64Plus-menubalk zichtbaar en
klikbaar. Het venster reserveert daarvoor ruimte boven het spelbeeld, zodat de
menubalk het spel nooit overlapt. In fullscreen wordt de menubalk verborgen.

Maximaliseren tijdens een spel laat het beeld het beschikbare venster vullen
met behoud van de aspect ratio uit de graphics-instellingen. Start een spel
terwijl het shell-venster al gemaximaliseerd is, dan blijft het gemaximaliseerd:
de game vult direct de bestaande clientruimte zonder eerst naar de windowed-maat
terug te springen. Bij terugkeren naar een gewoon venster herstelt P64Plus de
ingestelde windowed-resolutie; de menubalk en statusbalk blijven daarbij op hun
plaats.

## Iconen

De shell gebruikt Lucide-iconen (`search`, `list`, `layout-grid`, `library`,
`history`, `star` en `x`) als 32-bpp ICO-resources, in een teal en een gedempte variant.
Ze worden met `DrawIconEx` getekend in het zoekveld, de `Tabel`/`Grid`-knoppen
en de sidebar. De menubalk gebruikt daarnaast eenvoudige, Lucide-achtige iconen
voor `File`, `System`, `Options`, `Debugger` en `Help`. De menubalk is 40 px
hoog (software-schaalbaar via DPI) en de iconen zijn 24 px. Er zijn geen game-,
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

`build.bat` kopieert de hele boom tijdens elke build naar:

```text
Bin\Win32\Release\Config\Covers\title_covers\...
Bin\Win32\Release\Config\Covers\box_covers\...
Bin\x64\Release\Config\Covers\...
```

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
Gebruik `rebuild-cover-cache.bat` om beide caches handmatig te wissen. Dat
script verwijdert alleen de caches en hun `.tmp`-bestanden, nooit de PNG's, en
sluit geen draaiend Project64-venster. Een PNG die alleen van naam verandert,
valt niet altijd op omdat het aantal en de schrijftijd gelijk blijven; wis de
cache dan met dat script. Doordat de preview al op de uiteindelijke
weergavegrootte is voorbereid, is het resultaat scherper dan de eerdere
halftone-schaal van de volledige afbeelding.

## Bouwen (vanuit een git clone)

Een gewone clone is genoeg; er zijn geen submodules:

```bat
git clone https://github.com/<owner>/<repo>.git P64Plus
cd P64Plus
build-win32.bat
```

Met de helper hoef je de clone-opdracht niet zelf te typen:

```bat
clone-beta.bat
```

De bat gebruikt de map waarin hij zelf staat als bron en maakt
`P64Plus_beta_tester` naast die map aan. Er staan geen vaste schijf- of
mappaden in; de standaardbranch is `beta/p64plus`. Hij stopt na de clone en
laat de build aan jou. Alles is te overschrijven met argumenten:

```bat
clone-beta.bat https://github.com/<owner>/<repo>.git MijnP64Plus beta/p64plus
```

Let op: de gekozen branch moet in de opgegeven repository bestaan.

`build.bat` controleert of de GLideN64- en SDL-broncode aanwezig is. Die zit
gewoon in de repository, dus er wordt niets gedownload en `git submodule` is
niet meer nodig. Ontbreekt de map toch, dan stopt de build met een duidelijke
melding; clone de repository dan opnieuw.

Vereisten: Visual Studio met de workload `Desktop development with C++` (plus
de Windows 10 SDK). Git is niet nodig om te bouwen: de broncode van GLideN64 en
SDL zit in de repository, dus ook een gedownloade zip (zonder `.git`) bouwt.
Git heb je alleen nodig om te klonen of bij te werken. De uitvoer staat in
`bin\Release\P64Plus.exe` (Win32) en `bin\Release64\Project64.exe` (x64).

Zonder platformargument bouwt `build.bat` zowel Win32 als x64 (Release, alle
plugins); met `Win32` of `x64` bouw je één platform. Standaard gebeurt dat
serieel (`/m:1`), zodat een release reproduceerbaar blijft en fouten
makkelijk te herleiden zijn. Met `-fast` gebruikt de build alle logische cores,
zowel over projecten als binnen een project (`/MP`):

```bat
build.bat -fast
build.bat Release Win32 -allplugins -fast
```

Voor een complete release in één keer is er `build_all.bat`. Dat bouwt Release
Win32 met alle plugins, de installer, de draagbare ZIP en het coverpakket, en
controleert daarna of alle artefacten bestaan. Het script roept `build.bat` en
`package.bat` aan, dus er is geen dubbele buildlogica:

```bat
build_all.bat
```

Het resultaat:

```text
bin\Release\P64Plus.exe
bin\Release\Setup P64Plus 3.0.exe
Package\P64Plus-Win32.zip
Package\P64Plus-Covers.zip
```

Is een build afgebroken of blijven er oude objectbestanden staan, gebruik dan
`clean.bat`. Dat verwijdert de MSBuild-tussenmap, pakket-staging en de
gegenereerde EXE/DLL-symbolen in `Bin\<platform>\<config>`. Je configuratie,
covers, saves, logs en de runtime-plugins in `Plugin\` blijven staan. Sluit
Project64 wel eerst af; het script weigert te draaien zolang dat proces open is.

```bat
clean.bat
build.bat
```

## Draagbare map en ZIP

`Bin\<platform>\Release` is de ontwikkeluitvoer. De `Config\Project64.cfg` daar
verwijst voor het gemak terug naar de `Config`-map in de repository; daarom
staan ontwikkelcaches en instellingen tijdens het programmeren nog in de
source-map. Dat is bewust: je hoeft dan niet bij elke build je eigen
instellingen en covers te kopiëren.

Voor distributeurs is er `package.bat`. Dat maakt een losstaande map
`Package\P64Plus-<platform>` met daarin de EXE, `Config`, `Plugin`, `Lang`,
`Scripts` en lege `Save`/`Logs`/`Screenshots`/`Textures`-mappen. De map krijgt
geen `Project64.cfg` mee; bij de eerste start maakt P64Plus die zelf aan. Alle
instellingen, covers en caches komen daardoor in `Config` van die draagbare map
terecht, niet in de repository. De PNG-covers worden meegeleverd;
`Covers.title.cache` en `Covers.box.cache` niet, want die worden bij de eerste
start opnieuw opgebouwd.

```bat
package.bat x64
package.bat Win32
package.bat
```

Zonder argument worden beide platformen verpakt. Het resultaat staat in
`Package\P64Plus-<platform>.zip` en kan direct naar iemand anders worden
gestuurd. Zip je handmatig, pak dan de inhoud van de losstaande map in, niet de
`Bin`-map.

Naast de platform-ZIP maakt `package.bat` ook `Package\P64Plus-Covers.zip` met
alleen `Config\Covers`. Dat is een optionele download voor wie de installer
gebruikt of alleen de cover-art wil bijwerken: uitpakken en de `Config`-map
samenvoegen met de bestaande `Config`-map naast `P64Plus.exe`. De covers zitten
dus én in de draagbare ZIP én in dit aparte archief. Alleen het coverpakket
maken kan met:

```bat
package.bat covers
```

## Installer

`build.bat release win32 -installer` bouwt naast de EXE ook
`Bin\Release\Setup P64Plus 3.0.exe`. Die installeert naar
`C:\Program Files (x86)\P64+` en zet daar de EXE, de RDB's, de plug-ins,
`Lang`, cheats, enhancements en de licenties neer. Er zit geen
`Project64.cfg` in, dus de eerste start maakt een schone config aan.

De installer bevat **geen covers**: hij maakt alleen lege
`Config\Covers\title_covers` en `Config\Covers\box_covers`-mappen aan. Wie
cover-art wil, pakt `P64Plus-Covers.zip` uit boven die installatiemap. Zo
blijft de setup klein (ca. 6 MB) in plaats van ca. 235 MB.

## Licenties

P64Plus/Project64 valt onder de GNU GPL v2 (`license.md`). De ingebouwde
GLideN64-plugin is ook GPLv2 en wordt door dit project aangepast; de vendored
revisie en de lokale wijzigingen staan in `Source\GLideN64\VENDORED.md`. SDL
valt onder de zlib-licentie.

`package.bat` neemt de licentiebestanden mee naar `licenses\` in de draagbare
map en de ZIP, samen met een korte bronverwijzing. Deel je een ZIP met iemand
anders, zorg dan dat de bijbehorende broncode van de meegeleverde binaries
beschikbaar is; de GPLv2 vraagt dat bij verspreiding.

## Revertpunt

Revertpunt vóór de GUI-wijzigingen: tag `pre-xbox-shell` / commit `06eb2af7f`.
De tagnaam is historisch en blijft ongewijzigd; de huidige naam is P64Plus.
Een kopie van de source vóór de themawijzigingen is apart bewaard.
