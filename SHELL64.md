# Shell64

Shell64 is de enige ROM-browser in Project64. De oude `SysListView32`-lijst,
de classic-weergave en alle schakelaars zijn verwijderd.

## Gedrag

- De shell verschijnt automatisch zodat er geen game draait.
- Tijdens een game is de shell verborgen en wordt het beeld door de video-plugin getekend.
- Na afsluiten van een game komt de shell automatisch terug.
- Er is geen F9/Escape-omschakelaar en geen instelling meer voor de oude browser.

## Weergaven

- **Tabel**: platte tabel met kolommen voor titel, ID, status, genre, spelers en bestandsnaam.
- **Grid**: de tegels met covers.
- Schakelen kan met de `Tabel` / `Grid`-knoppen in de topbar, met `Tab` of met `Y` op de gamepad.
- Beide weergaven gebruiken dezelfde gefilterde ROM-lijst en dezelfde selectie.

## Zoeken

- Klik op het zoekveld of druk op `/` om te typen.
- Het filter werkt op titel, bestandsnaam, volledig pad, interne naam, CartID, status, genre en developer.
- `Backspace` verwijdert tekens. Klik op de `X` in het zoekveld om direct te wissen; `Esc` wist het filter en sluit het zoekveld.
- Zolang het zoekveld actief is, worden menu-accelerators niet verwerkt, zodat typen geen sneltoets activeert.

## Bediening

- Toetsenbord: pijltjes, Home/End, PageUp/PageDown, Enter om te starten.
- Muis: klik om te selecteren, dubbelklik om te starten, scrollwiel scrollt.
- Gamepad (XInput): D-pad navigeert, **A** of **Start** start een ROM, **Y** wisselt van weergave, **B** activeert het zoekveld en **Back** wist het filter.

## Theme

De shell, menubalk en Windows-titelbalk gebruiken dezelfde donkere kleuren met
een teal accent: donker blauwgrijs (`#151D23`), een diepere achtergrond
(`#0B0F13`) en `#35BDA9` voor actieve elementen.

## Iconen

De shell gebruikt Lucide-iconen (`search`, `list`, `layout-grid`, `library`,
`history` en `x`) als 32-bpp ICO-resources, in een teal en een gedempte variant.
Ze worden met `DrawIconEx` getekend in het zoekveld, de `Tabel`/`Grid`-knoppen
en de sidebar. Er zijn geen game-, platform- of merkgebonden iconen.

Lucide is ISC-licentie; `search` en `x` zijn daarnaast afgeleid van Feather
(MIT). De volledige licentietekst staat in
`Source/Project64/UserInterface/Icons/LICENSE-Lucide.txt`.

## Covers

PNG-covers gaan in de Project64-configmap:

```text
Bin\Win32\Release\Config\Covers\<CartID>.png
Bin\Win32\Release\Config\Covers\<ROM-bestandsnaam>.png
```

Voorbeeld: `NSME.png` of `Super_Mario_64.png`. Zonder cover toont de tegel een
voorloopletter. Covers worden aspect-ratio-behoudend en met halftone-filtering
geschaald. `Config\Covers\convert-to-argb.ps1` zet palet-PNG's om naar 32-bit ARGB;
originalen staan in `Config\Covers\_original`. Zie ook `Config\Covers\README.txt`.

## Revertpunt

Revertpunt vóór de GUI-wijzigingen: tag `pre-xbox-shell` / commit `06eb2af7f`.
De tagnaam is historisch en blijft ongewijzigd; de huidige naam is Shell64.
Een kopie van de source vóór de themawijzigingen staat in `D:\AI\projects\project64_source`.
