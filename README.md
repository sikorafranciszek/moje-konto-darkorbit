# Moje konto DarkOrbit

Nieoficjalny klient DarkOrbit na Windows. W jednym oknie masz:

- **grę**, z wyborem od 60 do 240 klatek na sekundę,
- **strony konta**: hangar, sklep, Skylab, aukcje, bramki i resztę,
- **licytowanie za kredyty**, które przebija stawki tuż przed końcem aukcji, do Twojego limitu.

Projekt nie jest powiązany z Bigpointem. **Automatyczne licytowanie i zmieniony klient mogą łamać regulamin gry. Używasz go na własne ryzyko, włącznie z utratą konta.**

## Czego potrzebujesz

- 64-bitowego Windowsa 10 lub 11 ze składnikiem [WebView2](https://developer.microsoft.com/microsoft-edge/webview2/). Na Windowsie 11 zwykle już jest.
- Pliku Flasha do samej gry. Jeśli masz [DarkBota](https://github.com/darkbot-reloaded/DarkBot), program użyje jego pliku. Jeśli nie, w zakładce **Gra** pojawi się przycisk **Pobierz Flash (13 MB)**. Pobiera on ten sam plik z serwera DarkBota i zapisuje go tylko wtedy, gdy zgadza się suma kontrolna.

## Jak uruchomić

1. Pobierz plik `.zip` z [najnowszego wydania](../../releases/latest) i rozpakuj go do osobnego folderu.
2. Uruchom `Moje konto DarkOrbit.exe`. Program nie jest podpisany, więc Windows może ostrzec przed nieznanym wydawcą.
3. Wpisz serwer, np. `gbl6`, i wklej SID, czyli ciasteczko `dosid` ze strony gry na adresie z tym serwerem.

**SID daje dostęp do Twojego konta. Nikomu go nie podawaj.** Program wysyła go tylko do serwera gry i nie zapisuje na dysku. Nowe logowanie unieważnia stary SID.

## Gra

- Uruchomienie gry rozłącza bota i każdy inny klient na tym samym koncie.
- F11 włącza i wyłącza pełny ekran.
- Liczbę klatek zmienisz na górnym pasku, także w trakcie lotu.

Liczba klatek zależy głównie od szybkości jednego rdzenia procesora. Na Ryzenie 7 5700G i RTX 4060 Ti było ok. 270 klatek w spokojnym miejscu i ok. 120–160 w walce lub w tłoku. Co kilka sekund obraz może stanąć na ok. 0,1 s, bo gra sprząta pamięć.

Przyspieszenie działa tylko z jedną wersją pliku Flasha. Przy innej gra powinna działać bez zmian, z 60 klatkami.

## Licytowanie

**Przycisk „Licytuj” wydaje prawdziwe kredyty z gry**, w każdej rundzie, aż do zatrzymania. Przed startem zobaczysz listę przedmiotów i limitów. „Próba bez wydawania” niczego nie wysyła.

Ceny skaczą zwykle w ostatnich sekundach. Program nigdy nie da więcej, niż wpiszesz, ale wygranej nie gwarantuje. Gdy gra poprosi o captchę, zatrzyma się i poczeka na Ciebie.

Obok programu powstają pliki `przebieg.txt`, `klatki.txt` i `ustawienia-licytacji.json`. Nie ma w nich SID-u.

## Co program zmienia we Flashu

Tylko w swojej pamięci, pliki Flasha i gry zostają bez zmian. Szczegóły są w [`src/frame_rate.cpp`](src/frame_rate.cpp) i [`src/fast.cpp`](src/fast.cpp):

- znosi limit 60 klatek i nie czeka na odświeżenie monitora,
- rysuje okna i napisy ok. 45–60 razy na sekundę, a kosmos w każdej klatce,
- pomija tysiące obiektów, które i tak nic nie robią,
- zastępuje czekanie przy odczycie zegara losowym przesunięciem, jak w przeglądarkach,
- wyłącza opis ekranu dla czytników. **Z czytnikiem ekranu gra nie będzie działać.**

## Budowanie

Potrzebujesz Visual Studio 2022 albo jego Build Tools z C++.

```powershell
powershell -ExecutionPolicy Bypass -File get_sdk.ps1
.\build.bat
```

Program powstanie w folderze `out`. Testy uruchomisz w Git Bash przez `tests/run.sh`, potrzebny jest do nich Node 22 i plik Flasha od DarkBota. Nie używają żadnego konta.
