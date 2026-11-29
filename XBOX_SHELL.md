# Xbox Shell

De Xbox-achtige shell is nu de enige ROM-browser in Project64. De oude
`SysListView32`-lijst, de classic-weergave en alle schakelaars zijn verwijderd.

## Gedrag

- De shell verschijnt automatisch zodat er geen game draait.
- Tijdens een game is de shell verborgen en wordt het beeld door de video-plugin getekend.
- Na afsluiten van een game komt de shell automatisch terug.
- Er is geen F9/Escape-omschakelaar en geen instelling meer voor de oude browser.

## Bediening

- Toetsenbord: pijltjes, Home/End, PageUp/PageDown, Enter om te starten.
- Muis: klik om te selecteren, dubbelklik om te starten, scrollwiel scrollt.
- Gamepad (XInput): D-pad navigeert, **A** of **Start** start een ROM.

## Theme

De shell, menubalk en Windows-titelbalk gebruiken dezelfde donkere kleuren met
amber accenten. De kleuren komen overeen met het donkere thema van de Victory-launcher.

## Covers

PNG-covers gaan in de Project64-configmap:

```text
Bin\Win32\Release\Config\Covers\<CartID>.png
Bin\Win32\Release\Config\Covers\<ROM-bestandsnaam>.png
```

Voorbeeld: `NSME.png` of `Super_Mario_64.png`. Zonder cover toont de tegel een
voorloopletter. Zie ook `Config\Covers\README.txt`.

## Revertpunt

Revertpunt vóór de GUI-wijzigingen: tag `pre-xbox-shell` / commit `06eb2af7f`.
Een kopie van de source vóór de themawijzigingen staat in `D:\AI\projects\project64_source`.
