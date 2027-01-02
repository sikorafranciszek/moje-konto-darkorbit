<img src="icon/mydo.svg" width="96" alt="">

# MYDO

Nieoficjalny klient DarkOrbit na Windows, dawniej „Moje konto DarkOrbit”. W jednym oknie masz:

- **grę**, z wyborem od 60 do 240 klatek na sekundę,
- **strony konta**: hangar, sklep, Skylab, aukcje, bramki i resztę,
- **licytowanie za kredyty**, które przebija stawki tuż przed końcem aukcji, do Twojego limitu,
- **statystyki**: ile kredytów i uridium zarabiasz na godzinę,
- **bota do palladium**, który zbiera je na 5-3 i sprzedaje na 5-2, także w tle,
- **bota do skrzynek**, który zbiera skrzynki bonusowe i słoneczne na wybranej mapie i nikogo nie bije.

Projekt nie jest powiązany z Bigpointem. **Bot, automatyczne licytowanie i zmieniony klient łamią lub mogą łamać regulamin gry. Używasz go na własne ryzyko, włącznie z utratą konta.**

## Czego potrzebujesz

- 64-bitowego Windowsa 10 lub 11 ze składnikiem [WebView2](https://developer.microsoft.com/microsoft-edge/webview2/). Na Windowsie 11 zwykle już jest.
- Pliku Flasha do samej gry. Jeśli masz [DarkBota](https://github.com/darkbot-reloaded/DarkBot), program użyje jego pliku. Jeśli nie, w zakładce **Gra** pojawi się przycisk **Pobierz Flash (13 MB)**. Pobiera on ten sam plik z serwera DarkBota i zapisuje go tylko wtedy, gdy zgadza się suma kontrolna.

## Jak uruchomić

1. Pobierz plik `.zip` z [najnowszego wydania](../../releases/latest) i rozpakuj go do osobnego folderu.
2. Uruchom `MYDO.exe`. Program nie jest podpisany, więc Windows może ostrzec przed nieznanym wydawcą.
3. Wpisz serwer, np. `gbl6`, i wklej SID, czyli ciasteczko `dosid` ze strony gry na adresie z tym serwerem.

**SID daje dostęp do Twojego konta. Nikomu go nie podawaj.** Program wysyła go tylko do serwera gry. Zapisuje go tylko wtedy, gdy zaznaczysz **Zapamiętaj mnie na tym komputerze**. Jest wtedy zaszyfrowany przez Windows dla Twojego konta w systemie, a **Zmień konto** go usuwa. Nowe logowanie unieważnia stary SID, więc czasem trzeba wkleić świeży.

## Aktualizacje

Przy starcie program sprawdza na GitHubie, czy jest nowsza wersja. Jeśli tak, sam się podmienia i uruchamia ponownie, a ustawienia zostają. Gdy nowa wersja wyjdzie w trakcie gry albo licytowania, na pasku pojawi się tylko przycisk **Aktualizuj**.

Program przyjmuje wyłącznie wersje podpisane kluczem tego projektu. Wersje 1.0.0 i 1.0.1 nie umieją się aktualizować, więc nowszą trzeba raz pobrać ręcznie.

## Gra

- Uruchomienie gry rozłącza bota i każdy inny klient na tym samym koncie.
- F11 włącza i wyłącza pełny ekran.
- Gdy gra chce otworzyć stronę konta, na przykład hangar, na pasku pojawia się na chwilę przycisk **Otwórz**. Gra zostaje na ekranie.
- Liczbę klatek zmienisz na górnym pasku, także w trakcie lotu.

Liczba klatek zależy głównie od szybkości jednego rdzenia procesora. Na Ryzenie 7 5700G i RTX 4060 Ti było ok. 270 klatek w spokojnym miejscu i ok. 120–160 w walce lub w tłoku. Co kilka sekund obraz może stanąć na ok. 0,1 s, bo gra sprząta pamięć.

Przyspieszenie działa tylko z jedną wersją pliku Flasha. Przy innej gra powinna działać bez zmian, z 60 klatkami.

## Bot

Zakładka **Bot** zamienia program w bota z minimapą. Na górze wybierasz, co ma robić: **Palladium** albo **Skrzynki**. Dla obu:

- Minimapa w grze musi być otwarta, a skok przez portal pod klawiszem J.
- **Do traya** chowa program do ikon przy zegarze. Bot działa dalej, a o zatrzymaniu powie powiadomienie.
- W zakładce **Gra** można oglądać, jak bot leci. Twoja mysz i klawiatura są wtedy w grze wyłączone, żeby mu nie przeszkadzać. **Wyłącz bota** oddaje Ci sterowanie.
- Omija miny, które widać na mapie, i ściany, na przykład labirynt na 5-1.
- Zatrzymuje się sam przy captchy i przy ciągłym zrywaniu połączenia. Captchy nie rozwiązuje.

### Skrzynki

Wybierz mapę i rodzaje skrzynek, a potem kliknij **Start**. Bez wybranej mapy zbiera tam, gdzie stoi statek.

- Nigdy nie strzela, ani do mobów, ani do graczy. Leci do najbliższej skrzynki, a taką, do której ktoś ma bliżej, zostawia.
- Skrzynki **bonusowe** i **słoneczne** zbiera od razu. **Inne** to pozostałe z wydarzeń. Skrzynek na klucze i ładunku ze statków nie rusza.
- Gdy strzela do niego gracz, od razu ucieka do portalu i czeka, aż będzie spokojnie. Gdy biją go i tam, przeskakuje na drugą stronę, a potem wraca. Z map, na które nie prowadzi stamtąd prosty powrót, jak 5-2, skacze dopiero poniżej progu życia. Przed mobami ucieka dopiero poniżej ustawionego progu życia.
- Sam włącza niewidzialność, jeśli **CPU maskujące leży na pasku szybkiego wyboru** w grze. Naciska zwykły klawisz tego miejsca: 1–0 albo F1–F10. Każde włączenie zużywa jedno maskowanie, więc robi to najwyżej raz na minutę. Bez niego zbiera jako widoczny statek.
- Po zniszczeniu wybiera naprawę przy najbliższym portalu i zbiera dalej. **Gra może za nią pobrać uridium**, koszt widać na liście zdarzeń. Gdy tej naprawy nie ma albo Cię na nią nie stać, naprawia się w bazie i wraca. Po szóstym zniszczeniu w ciągu godziny się zatrzymuje.

### Palladium

Po kliknięciu **Start** statek leci na 5-3, zbiera palladium, a z pełną ładownią leci sprzedać je w rafinerii na 5-2 i wraca. Z 5-3 na 5-2 leci przez 4-4, mapę x-5, 4-5 i 5-1.

- Szuka w mgle na dole 5-3, bo tam odradza się palladium. **Zaznacz obszar na 5-3** pozwala wybrać myszką inne miejsce.
- Zabija moby, które do niego strzelają, krążąc na końcu zasięgu lasera, i zbiera przy tym rudę obok. Nie rusza spokojnych mobów, cudzych, tych najsilniejszych, jak Battleray, ani takich, których niszczenie trwałoby zbyt długo. Strzela tą amunicją, którą masz wybraną, a atak musi być pod klawiszem Ctrl.
- Do portalu ucieka dopiero, gdy życie spadnie poniżej ustawionego progu, i tam się naprawia. Przez portal skacze tylko, gdy nadal go biją i grozi mu zniszczenie.
- W drodze na inną mapę nie walczy, tylko leci prosto do portalu. Walkę zaczyna dopiero wtedy, gdy moby dwa razy zmuszą go tam do odwrotu.
- Nie zbiera rudy leżącej tuż przy minach.
- Po zniszczeniu statku się zatrzymuje.
- Sprzedaż działa przy zwykłym układzie okna handlu.

## Wygląd

Ekrany programu są w folderze `ui`: `bar.html` (ramka okna, pasek i logowanie), `panel.html` (gra, boty, licytacje, statystyki) i to, co mają wspólne. `build.bat` wkłada je do programu. Planetę i mgławicę rysuje karta graficzna (`space.js`), a tylko na ekranie logowania i startu gry.

## Statystyki

Zakładka **Statystyki** pokazuje zarobione i wydane kredyty, uridium, doświadczenie i honor, a także zarobek na godzinę: średni i z ostatnich 10 minut. Zarobek kredytów i uridium widać też na belce okna. Liczy się tylko czas z włączoną grą w tym programie. Po zmianach w grze odczyt może przestać działać do następnej aktualizacji.

## Licytowanie

**Przycisk „Licytuj” wydaje prawdziwe kredyty z gry**, w każdej rundzie, aż do zatrzymania. Przed startem zobaczysz listę przedmiotów i limitów. „Próba bez wydawania” niczego nie wysyła.

Ceny skaczą zwykle w ostatnich sekundach. Program nigdy nie da więcej, niż wpiszesz, ale wygranej nie gwarantuje. Gdy gra poprosi o captchę, zatrzyma się i poczeka na Ciebie.

Obok programu powstają pliki `przebieg.txt`, `klatki.txt` i `ustawienia-licytacji.json`. Nie ma w nich SID-u.

## Gdy antywirus blokuje program

Program nie ma płatnego podpisu i sam się aktualizuje, więc antywirus może go czasem pomylić ze szkodliwym. Najpierw sprawdź, czy plik pochodzi z [wydań tego projektu](../../releases). Jeśli tak, przywróć go w **Zabezpieczenia Windows → Ochrona przed wirusami i zagrożeniami → Historia ochrony**. Wykluczenie dodaj tylko wtedy, gdy blokada wraca, i tylko dla folderu tego programu, bo niczego w nim Windows już nie sprawdzi.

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

Program powstanie w folderze `out`. Testy uruchomisz w Git Bash przez `tests/run.sh`, potrzebny jest do nich Node 22 i plik Flasha od DarkBota. Nie używają żadnego konta. Otwierają na chwilę okna, więc wygodniej puścić je przez `tests/docker/run.sh`: uruchamia osobnego Windowsa w Dockerze (Docker Desktop na Windows 11, za pierwszym razem pobiera około 5 GB) i robi wszystko tam.

Wydania składa `tools/release.ps1`. Aktualizacje podpisuje klucz, którego nie ma w repozytorium. We własnej wersji programu zrób swój przez `tools/new_key.ps1` i zmień adres oraz `KEY` w `src/update.cpp`.
