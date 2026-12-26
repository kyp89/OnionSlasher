# Onion Slasher

Cebula z mieczem kontra dynia-gangster z kijem baseballowym (C++ / raylib 6.2). Gracz steruje cebulą, przeciwnikiem steruje AI – po pokonaniu spod ziemi wyłania się nowy, losowo: dynia albo jeden z pięciu buraków. Co trzy walki dochodzi dodatkowy przeciwnik: walki 1–3 to jeden, 4–6 dwóch i tak dalej, najwyżej sześciu naraz. Dwóch takich samych nigdy nie ma na raz, a następna walka zaczyna się po pokonaniu wszystkich (`walki_na_dodatkowego` i `max_przeciwnikow` w ustawieniach).

## Modele

| Plik w `assets/` | Co to |
|---|---|
| `cebula_gracz.glb` | gracz (startuje z mieczem) |
| `cebula_bohaterka.glb` | bohaterka, druga postać do wyboru (bez tego pliku gra pokazuje `cebula.glb`) |
| `cebula_gracz_swieta.glb`, `cebula_bohaterka_swieta.glb`, `cebula_bohaterka_swieta_krotka.glb` | stroje świąteczne: bohater, bohaterka w długiej i w krótkiej sukience (bez pliku stroju nie ma na ekranie wyboru) |
| `cebula_gracz_budowlaniec.glb`, `cebula_bohaterka_budowlaniec.glb` | strój budowlańca obu postaci |
| `cebula_*_gornik_galowy.glb`, `cebula_*_gornik.glb` | stroje górników obu postaci: galowy (orkiestra górnicza) i roboczy |
| `cebula_gracz_goral.glb`, `cebula_bohaterka_goralka.glb` | stroje Czarnych Górali z okolic Piwnicznej |
| `cebula_gracz_harcerz.glb`, `cebula_bohaterka_harcerka.glb` | mundury harcerskie ZHR, dorośli instruktorzy |
| `cebula_gracz_strazak.glb`, `cebula_bohaterka_strazaczka.glb` | stroje strażaków śląskiej OSP |
| `cebula_gracz_strazak_prl.glb`, `cebula_bohaterka_strazaczka_prl.glb` | strażacy z czasów Stara 25 |
| `cebula_gracz_garnitur.glb`, `cebula_gracz_bez_marynarki.glb`, `cebula_bohaterka_suknia_czarna.glb`, `cebula_bohaterka_suknia_czerwona.glb`, `cebula_bohaterka_suknia_*_krotka.glb` | stroje galowe: garnitur, wersja bez marynarki, suknia czarna i czerwona, długa i krótsza |
| `cebula.glb` | poprzednia cebula, model tymczasowy bohaterki |
| `dynia.glb` | przeciwnik (wariant): dynia z kijem |
| `burak_reworked.glb` | przeciwnik (wariant): burak z siekierą |
| `burak_cygaro.glb` | przeciwnik (wariant): burak w okularach z cygarem, z siekierą |
| `burak_zly.glb` | przeciwnik (wariant): zły burak bez koszulki, z łomem |
| `burak_okularnik.glb` | przeciwnik (wariant): brzuchaty burak w kwadratowych okularach, z saperką |
| `burak_zaspany.glb` | przeciwnik (wariant): zaspany burak z brzuchem, z mieczem |
| `przeszkadzajka_sanitariusz.glb`, `przeszkadzajka_rzucacz.glb` | czapka i plecak Sanitariusza, kaszkiet i skrzynka Rzucacza; gra zakłada je na zwykłego buraka |
| `butelka.glb` | butelka, którą rzucają przeciwnicy |
| `apteczka.glb` | apteczka z pokonanego przeciwnika |
| `strzykawka.glb` | strzykawka w dłoni przy użyciu apteczki |
| `bronie/*.glb` + `bronie/bronie.ini` | bronie: miecz, kij, siekiera, łom, saperka, pistolet, karabin, strzelba, kilof, łopata, młot, ciupaga, miecz rycerski, miecz dwuręczny i ich ustawienia |
| `dzwieki/*.wav` + `dzwieki/dzwieki.ini` | dźwięki (wszystkie na licencji CC0), ich głośności i lista zdarzeń |
| `przyciski/ps/*.png`, `przyciski/xbox/*.png` + `przyciski/przyciski.ini` | obrazki przycisków pada (Kenney, CC0) i wybór zestawu |
| `muzyka/*.ogg` + `muzyka/muzyka.ini` | muzyka, jej głośność i listy utworów; autorzy w `muzyka/AUTORZY.txt` |
| `mapy/mapy.ini` + `mapy/<nazwa>/` | mapy z Blendera: domyślna mapa i nazwy w menu, układ, klocki, obrazek |
| `fizyka.ini` | fizyka bandany, włosów i innych luźnych elementów |
| `burak.glb` | stary model buraka (na razie nieużywany) |

Wszystkie postacie mają ten sam szkielet i animacje co burak. Broń jest przypinana do kości `bron` (w `burak.glb`: `siekiera`). Każda broń to jeden plik z chwytem w punkcie (0,0,0), który pasuje do każdej postaci. Modele eksportuje dodatek Blendera `blender_plugins/claude_workdir/addons/claude_onionslasher_export.py` (panel N > OnionSlasher).

*[English version](README.md)*

## Sterowanie

| Akcja | Klawiatura i mysz | Pad (PS5 / Xbox) |
|---|---|---|
| Ruch | WSAD | lewa gałka |
| Kamera | mysz | prawa gałka |
| Bieg | Shift | R2 / L3 |
| Skok | Spacja | Krzyżyk / A |
| Unik (2× szybko z kierunkiem ruchu = przewrót w tę stronę) | Ctrl / C | Kółko / B |
| Atak (2× = combo) | LPM | Kwadrat / R1 |
| Atak z góry (2× = dwa ciosy z góry) | atak w ruchu do przodu | tak samo |
| Blok (wciśnięty w porę = parada) | PPM (trzymany) | L1 (trzymany) |
| Wypad: pchnięcie bronią z doskokiem | unik w przód + atak (do 0,2 s, w dowolnej kolejności) | tak samo |
| Kopnięcie: odpycha przeciwnika | trzymany blok + atak | tak samo |
| Zmiana broni (nie w trakcie ciosu) | E = następna, 1–9 = konkretna | krzyżak w górę |
| Koło broni (gra zwalnia, puszczenie wybiera): palna po lewej, biała po prawej | F trzymany + mysz | Trójkąt / Y trzymany + lewa gałka |
| Koło broni: następna / poprzednia broń w kategorii | kółko myszy w dół / w górę | R1 / L1 |
| Broń palna: strzał | LPM | R1 |
| Broń palna: celowanie znad ramienia | PPM (trzymany) | L2 (trzymany) |
| Broń palna: blok | Q / środkowy przycisk (trzymany) | L1 (trzymany) |
| Broń w jednej / w obu rękach (pistolet i broń biała, nie w trakcie ciosu) | F (krótko) | Trójkąt / Y (krótko) |
| Broń palna: przeładowanie (gra nie przeładowuje sama) | R | Kwadrat |
| Lock na przeciwniku (przy kilku: ten najbliżej środka ekranu) | Q / środkowy przycisk (trzymany) | L2 (trzymany) |
| Zoom | kółko myszy | krzyżak prawo / lewo |
| Użycie apteczki | H | krzyżak w dół |
| Drzewko umiejętności (po rundzie otwiera się samo) | K | R3 |
| Język | L | Share / Select |
| Kursor myszy | TAB (Windows) | – |
| Muzyka: następny utwór, włącz / wyłącz | N, M | – |
| Wczytaj pliki .ini | F5 (Windows) | – |
| Menu: ustawienia, sterowanie, gra od nowa, powrót do menu, wyjście | Esc | Options / Start |
| Informacje do testowania (pokaż / ukryj) | F1 | – |
| Portal na arenę bossa od razu (po włączeniu F1) | B | – |
| Portal prosto do głównego bossa (po włączeniu F1) | G | – |
| Ta walka od nowa, z Sanitariuszami i Rzucaczami (po włączeniu F1) | V | – |
| Poziom presji przeciwników wyżej, po najwyższym od zera (po włączeniu F1) | P | – |
| Znacznik w rejestrze walki | F2 (Windows) | – |

Na starcie gra pyta o język (polski / angielski). Potem wybierasz postać: bohatera albo bohaterkę (lewo / prawo, 1–2, mysz lub pad). Góra / dół albo strzałki w polu postaci zmieniają jej strój (zwykły, świąteczny, budowlańca, górnika: galowy lub roboczy, Czarnych Górali, mundur harcerski ZHR, strażaka OSP: współczesnego lub z czasów Stara 25, albo galowy w dwóch wersjach (u bohaterki w czterech); bohaterka ma dwa świąteczne, z długą i z krótką sukienką). Stroje różnią się tylko wyglądem. Na następnym ekranie wybierasz mapę: kopalnię, arenę z głównym bossem, ulicę albo zieloną arenę (Backspace albo Kółko / B wraca do postaci). Wszystkie wybory są zapamiętywane. Ustawienia otwiera tam przycisk w rogu, Esc albo Trójkąt / Y.

W menu w trakcie gry (Esc) „Zacznij od nowa” zaczyna od pierwszej walki tą samą postacią, na tej samej mapie, a „Powrót do menu” kończy rozgrywkę i wraca do wyboru postaci. Jedna rozgrywka to funkcja `Play` w `src/main.cpp`: jej stan to zmienne lokalne, więc nowe zmienne same się zerują.

## Ekran i rozdzielczość

Gra startuje na pełnym ekranie w rozdzielczości monitora, na którym działa. W menu (Esc) można zmienić rozdzielczość, przejść do okna i zmienić język. Zmiany działają od razu i są zapisywane w `display.txt` obok pliku .exe (skasowanie pliku przywraca ustawienia domyślne).

- Pełny ekran nie przełącza trybu monitora. Niższa rozdzielczość dotyczy świata 3D, który jest rozciągany na cały ekran, bez wygładzania krawędzi (MSAA). Napisy i menu zostają ostre.
- W oknie rozdzielczość to rozmiar okna.
- Interfejs skaluje się z ekranem: w kodzie ma zawsze co najmniej 1280 × 720 jednostek (`src/Ui.cpp`). Napisy 2D rysuj między `ui::Begin()` i `ui::End()`, a rozmiar ekranu bierz z `ui::Width()` i `ui::Height()`.
- Kod: `src/Display.cpp` (tryb i rozdzielczość), `src/SettingsMenu.cpp` (menu).

### Obrazki przycisków pada

Napisy w menu i podpowiedziach pokazują przyciski pada jako obrazki. Zestaw (PlayStation albo Xbox) wynika z nazwy podłączonego pada, a bez pada jest PlayStation. Steam i DS4Windows przedstawiają pada PlayStation jako Xbox, wtedy wpisz `zestaw = ps` w [assets/przyciski/przyciski.ini](assets/przyciski/przyciski.ini) (też działa F5).

W tekście (`src/Lang.cpp`) przycisk zapisuje się nazwą w klamrach, np. `R / {square}`. Nazwy są te same dla obu zestawów, lista `NAMES` jest w `src/ButtonIcons.cpp`. Taki napis rysuj przez `icons::Draw`, a jego szerokość licz przez `icons::Measure`.

### Informacje do testowania

F1 pokazuje informacje do testowania: sterowanie, pad, stan postaci i prędkość, skupienie przeciwnika, FPS i podpisy nad przeciwnikami. Na starcie są ukryte.

## Ustawienia

Wszystkie liczby (prędkości, życie, stamina, skupienie, AI, parada…) są w [assets/ustawienia.ini](assets/ustawienia.ini). Zmień wartość i wciśnij **F5** w grze – bez kompilacji.

### Tempo gry

W sekcji `[tempo]`: `baseMoveSpeed` i `baseAttackSpeed` działają na wszystkie postacie, a `playerMoveSpeedBuff` i `playerAttackSpeedBuff` tylko na gracza (1.25 = o 25% szybciej). `playerOneHandAttackSpeedBuff` dodatkowo przyspiesza ciosy i wypad gracza białą bronią trzymaną w jednej ręce (`Player::oneHandAttackSpeedBuff`). W kodzie buffy to `Player::moveSpeedBuff` i `Player::attackSpeedBuff`, można je zmieniać w trakcie gry. F5 przywraca wartości z pliku.

### Stamina i wycieńczenie

- Odnawianie rusza 1 s po ostatnim wysiłku. Dolna 1/3 paska odnawia się 3 razy szybciej, środkowa 2 razy szybciej, górna w tempie `stamina_odnawianie`.
- Zwykły cios i unik można zrobić także wtedy, gdy staminy jest za mało: zabiera resztę i działa w pełni.
- Stamina równa zero to wycieńczenie: pasek robi się czerwony i odlicza 2 s do startu odnawiania, który kończy wycieńczenie. Zwykłe ciosy są w tym czasie darmowe, ale zadają 1/5 obrażeń, trwają 2 razy dłużej i odbierają połowę skupienia. Gdy wycieńczenie kończy się w trakcie ciosu, cios od razu wraca do pełnego tempa. Unik też jest darmowy, ale o połowę krótszy (`wycienczenie_unik`) i nietykalny tylko przez pierwszą połowę (`wycienczenie_nietykalnosc`), a przewrotu nie ma. Blok pęka przy pierwszym ciosie. Kopnięcie działa jak zawsze bez staminy.
- Pełny cios, kopnięcie i blok wstrzymują odnawianie, słabe ciosy nie. Kolejne przełamanie bloku nie zaczyna odliczania od nowa.

Liczby: `stamina_*` i `wycienczenie_*`, osobno w `[gracz]` i `[przeciwnik]`.

### Drzewko umiejętności

Runda to pokonanie całej puli przeciwników. Każda daje punkt umiejętności i po chwili otwiera drzewko, a gra pod nim stoi. Punktów nie trzeba wydawać od razu, okno otwiera też K albo R3.

- Segment to cztery ścieżki po trzy punkty: siła ataku, szybkość ataku, stamina i zdrowie. Schodzą się w węźle, który daje bonus do wszystkiego.
- Węzeł kosztuje jeden punkt. Otwiera go pełna dowolna ścieżka tego segmentu, a on otwiera następny segment. Segmentów jest pięć, do pominiętych punktów można wrócić.
- Przy powrocie do gry okno pyta, czy zatwierdzić, czy cofnąć to, co przed chwilą wykupiono. Cofnięcie oddaje te punkty i zostaje w drzewku. Bonusy działają od zatwierdzenia, a zatwierdzonych nie da się już cofnąć.
- Procenty sumują się i mnożą liczby z pliku ustawień i `bronie.ini`. Siła działa na ciosy, wypad, kopnięcie i strzały, szybkość także na szybkostrzelność.
- Punkty zdrowia są na ekranie, gdzie `zycie = 10` to 100 punktów (`Player::HP_SHOWN`), więc +10 to jedno dodatkowe trafienie mieczem.
- Razem ze staminą rośnie jej odnawianie, więc pełny pasek wraca tak samo długo.
- Śmierć nie zabiera umiejętności. Zaczynają się od zera po „Zacznij od nowa” i „Powrót do menu”.

**Modyfikatory** (arkusz Modyfikatory w `notes/OnionSlasher.xlsx`). Kupiony węzeł daje wybór jednego z dwóch modyfikatorów z każdej pełnej ścieżki swojego segmentu, bez dodatkowych punktów. Ścieżkę można też zapełnić po kupieniu węzła. Odłożony wybór czeka, a węzeł pulsuje. Pełne ścieżki bez punktu na węzeł jeszcze nic nie dają: okno wtedy mówi, czego brakuje. Poziom (1-5) to liczba wyborów danego modyfikatora, liczy się wartość najwyższego poziomu, a różne modyfikatory działają razem.

| Ścieżka | Modyfikator 1, na poziom | Modyfikator 2, na poziom |
| --- | --- | --- |
| Siła ataku | +10% szans na ogłuszenie trafionego (1 s, tylko biała broń, bez kopnięcia) | ciosy bronią trzymaną oburącz: -10% staminy |
| Szybkość ataku | ruch szybszy o 20% | ciosy białą bronią w jednej ręce: -10% staminy |
| Stamina | odnawianie szybsze o 20% | wycieńczenie krótsze: 1,2 raza ... 2 razy |
| Zdrowie | apteczka leczy o 10 punktów więcej | +10% szans na apteczkę, dodawane do `apteczka_szansa` |

Liczby: sekcja `[modyfikatory]`. Odporność postaci na ogłuszenie z modyfikatora: `Player::stunChanceTaken` (0.5 = połowa szansy, dla bossów).

Liczby, długość ścieżki i liczba segmentów: sekcja `[umiejetnosci]`. Kod: zasady i bonusy w `Skills.hpp/.cpp`, okno w `SkillMenu.hpp/.cpp`.

### Życie i apteczki

Pokonany przeciwnik nie leczy już gracza i nie zwiększa maks. życia. Z szansą 30% upuszcza apteczkę, która znika po 15 s. Podnosi się ją, wchodząc na nią, najwyżej 3 naraz. Leczy dopiero po użyciu: H / krzyżak w dół zaczyna zastrzyk w udo, który trwa 1,3 s, a na jego końcu wraca 40% maks. życia. Postać idzie wtedy wolno. Trafienie, blok, unik, skok i atak przerywają zastrzyk, a apteczka zostaje. Po rundzie (cała pula albo boss pokonany) życie wraca najwyżej do 50%: gracz, który ma więcej, zostaje z tym, co ma. Dostaje też jedną apteczkę, ale tylko wtedy, gdy nie ma żadnej. Po mini bossie życie i apteczki wracają do pełna.

- Liczby: `apteczka_*`, `runda_zycie` i `runda_apteczki` w `[gra]`. Zastrzyk trwa `apteczka_uzycie` / `apteczka_tempo` sekund. Przyszły bonus powinien mnożyć `Player::healSpeedBuff` (w `SkillTree::Apply`, trzeba go też dopisać do `SkillTree::Base`).
- Kod: `src/Medkits.cpp` (leżące), `Player::StartHeal` i `ApplyHealPose` (zastrzyk, pozę liczy gra). Modele: `assets/apteczka.glb`, `assets/strzykawka.glb`.

### Pierwszeństwo bloku i uniku

Blok i unik gracza działają od razu, bez czekania na koniec własnej animacji. Przerywają cios w każdej chwili, wypad (poza kolejnym unikiem w przód), kopnięcie i odbicie ciosu od bloku przeciwnika. Przerwany cios nie rani, a jego stamina nie wraca.

- Blok działa też w skoku. Po uniku i przewrocie podnosi się, gdy tylko postać przestanie się przesuwać.
- Unik wciśnięty do 0,25 s za wcześnie (po trafieniu, w trakcie innego uniku, w locie) wykona się, gdy tylko będzie można.
- Podniesiony blok zatrzymuje ciosy ze wszystkich stron z przodu, także gdy dwóch przeciwników bije naraz.
- Ogłuszenia od przeciwnika zostają: po trafieniu, sparowanym ciosie i przełamaniu bloku trzeba poczekać.
- Po odbiciu od bloku nowy cios jest możliwy dopiero po 0,4 s, jak wcześniej.
- `obrona_pierwsza` w `ustawienia.ini`: 1 w `[gracz]`, 0 w `[przeciwnik]` (przeciwnicy bez zmian). Kod: `Player::defenseFirst`.

### Kierunek ciosu

- O stronie ciosu decyduje wychylenie gałki (albo klawisze) w chwili wciśnięcia ataku: przód = cios z góry, bok = płaski w tę stronę, tył i środek = ukośny.
- Drugi cios combo z gałką w inną stronę idzie w tamtą stronę. Kosztuje tyle samo i tak samo kończy combo.
- Gałka może dojść do 0,08 s po przycisku. Atak wciśnięty w trakcie drugiego ciosu czeka na jego koniec, a unik i blok go kasują.
- `atak_z_galki` w `ustawienia.ini`: 1 w `[gracz]`, 0 w `[przeciwnik]` (z ruchu postaci, combo zawsze w jedną stronę). Kod: `Player::StrikeFor`, `ComboFor`.

### Rejestrator walki

Gra zapisuje przebieg walki do `logi/walka_<data>.txt` obok pliku .exe (zostaje 10 ostatnich): przyciski, kierunek gałki, co stało się z każdym wciśniętym atakiem, animację i tempo ciosu, staminę, wycieńczenie i ogłuszenia. Wiersze z `!!` to miejsca do sprawdzenia, a F2 wstawia znacznik. Wyłącznik: `rejestr_walki = 0` w `[gra]`. Kod: `src/CombatLog.cpp`.

### Cios z góry

Atak w ruchu do przodu to pionowy cios znad głowy, a drugie wciśnięcie dodaje kolejny. Obrażenia, czas i koszt są takie jak przy ciosie ukośnym, który zostaje przy staniu i cofaniu się.

- `atak_z_gory` w `ustawienia.ini`: 1 w `[gracz]` (cios z góry w ruchu do przodu), 2 = także stojąc, 0 = dawny ukośny. Animacja `Atak_Przod`, kod: `Player::overheadAttack`.

### Wypad i kopnięcie

Mają je obie postacie gracza (animacje `Wypad` i `Kopniecie`), przeciwnicy nie. Liczby są w sekcji `[gracz]`: `wypad_*`, `koszt_wypadu`, `kopniecie_*`.

- Wypad zadaje 150% obrażeń broni i kosztuje 18 staminy ponad koszt uniku. Bez staminy zostaje zwykły unik. W trakcie wypadu postać nie jest nietykalna.
- Z bronią w obu rękach postać cofa ją do biodra, a potem wypycha poziomo, prosto przed siebie, w tors przeciwnika. Tę pozę liczy gra (`Player::LungeHold`), nogi są z animacji `Wypad`.
- Kolejny unik w przód (sam albo z atakiem) czeka, aż pchnięcie dojdzie do celu. Unik w bok, w tył i blok przerywają wypad od razu.
- Kopnięcie kosztuje tyle co zwykły atak, zadaje 10% obrażeń broni i odpycha o 1,6 m. Blok go nie zatrzymuje. Bez staminy też działa, ale bez obrażeń i odpycha o 1,1 m.

### Bronie

Lista jest w [assets/bronie/bronie.ini](assets/bronie/bronie.ini): obrażenia, szybkość, zasięg, koszt staminy i skala każdej broni (też działa F5). Przeciwnicy używają tych samych broni. Nowa broń:

1. model w Blenderze w kolekcji `BRONIE` (chwyt w (0,0,0), długość +Z, ostrze -Y),
2. eksport do `assets/bronie/` (`blender_plugins/claude_workdir/tools/export_bronie.py`),
3. nowa sekcja w `bronie.ini`. Kod gry zostaje bez zmian.

### Broń dwuręczna i chwyt oburącz

Kilof, łopata i młot (`dwurecz = 1` w `bronie.ini`) są zawsze trzymane oburącz. Pozostałą broń białą przekłada do obu rąk krótkie F albo Trójkąt / Y. Zasady są te same dla gracza i przeciwników.

| | Obrażenia | Szybkość ciosu | Koszt staminy | Odbierane skupienie |
|---|---|---|---|---|
| broń jednoręczna | 0,75–1,3 | 0,8–1,35 | 0,75–1,2 | 1 |
| ta sama broń oburącz | ×1,35 | ×0,8 | ×1,3 | ×1,4 |
| łopata | 1,9 | 0,62 | 1,6 | 1,7 |
| kilof | 2,2 | 0,55 | 1,8 | 2 |
| młot | 2,6 | 0,48 | 2,1 | 2,5 |

- Blok i parada bronią trzymaną w jednej ręce nie zatrzymują broni dwuręcznej: cios wchodzi jak bez bloku (napis „ZA SLABY BLOK!”). Zatrzymuje ją broń dwuręczna albo jednoręczna trzymana oburącz.
- Liczby broni są w `bronie.ini` (`skupienie`, `dwurecz`, `druga_dlon`), a mnożniki chwytu oburącz w `ustawienia.ini`, sekcja `[dwurecz]`.
- Burak z cygarem, zły burak i burak w okularach przychodzą losowo ze swoją zwykłą bronią albo z młotem, kilofem i łopatą (lista `heavy` w `src/main.cpp`). Gdy gracz trzyma broń dwuręczną, część przeciwników (`szansa_dwurecz` w `[ai]`) bierze swoją w obie ręce, a reszta tylko odskakuje.
- Pozy i zamachy liczy gra (`Player::ApplyTwoHandPose`), animacji nie trzeba. Nowa broń dwuręczna: chwyt prawej dłoni w (0,0,0), punkt lewej w `druga_dlon`.

### Ogłuszenie

Postać, której cios sparowano albo której przełamano blok, kiwa się i ma gwiazdki wokół głowy. Dotyczy gracza i przeciwników. Gwiazdki są tak długo, jak postać nie może działać, więc pokazują, kiedy można bezpiecznie uderzyć. Krótkie zachwianie po zwykłym trafieniu, bloku czy kopnięciu ich nie daje.

- Liczby w `ustawienia.ini`, sekcje `[gracz]` i `[przeciwnik]`: `gwiazdki_od` (od ilu sekund ogłuszenia), `gwiazdki_kiwanie` (stopnie). Czas ogłuszenia: `parada_ogluszenie`, `ogluszenie_przelamanie`.
- Kod: `Player::UpdateDaze` / `ApplyDazePose`, rysowanie w `include/DazeStars.hpp`. Bez animacji z Blendera, działa u każdej postaci.

### Ataki dystansowe przeciwników

Przeciwnik może rzucić butelką (z 4–12 m) albo zaatakować z doskoku (z 4–5 m). Robi to rzadko: cała pula ma wspólny zegar (6–11 s przerwy) i zwykle atakuje jeden naraz. Atakuje tylko ten, którego gracz ma przed sobą i na którego drodze nic nie stoi. Gdy wszyscy są za blisko, jeden co jakiś czas odchodzi na odległość ataku.

- Butelka leci tam, gdzie gracz stał w chwili rzutu. Omija ją unik albo bieg w bok, zatrzymuje blok i parada.
- Doskok to przysiad z bronią nad głową, skok i cios przy lądowaniu. Miejsce lądowania jest ustalone w chwili wybicia. Blok jedną ręką go nie zatrzymuje (jak broni dwuręcznej), blok oburącz tak.
- Doskok zabiera 2,5 razy tyle życia co zwykły cios tą bronią (`doskok_obrazenia`), np. siekierą 32 punkty ze 100, młotem 65.
- Trafienie w trakcie zamachu przerywa oba ataki.
- Liczby są w `ustawienia.ini`, sekcja `[dystans]`. Kod: `EnemyPool::UpdateRanged` (kto i kiedy), `Player::StartLeap` / `StartThrow` (ruch, bez animacji z Blendera), `src/Bottles.cpp` (butelki w locie). Model: `assets/butelka.glb`.

### Odpychanie napierającego gracza

Gdy gracz bez przerwy atakuje z bliska tego samego przeciwnika, ten odpycha go ręką i zaraz potem skacze za nim z doskoku. Szansa, że już odepchnął, rośnie równo od 0% po 1 s do 100% po 5 s napierania.

- Napieranie to czas między kolejnymi ciosami (albo strzałami) z najwyżej 3 m, jeśli dzieli je do 1,5 s. Dłuższa przerwa zmniejsza licznik, samo stanie obok nic nie robi.
- Odepchnięcie nie zabiera życia, przerywa cios gracza, a blok go nie zatrzymuje. Omija je unik. Ciosy gracza nie przerywają odpychania, kopnięcie tak.
- Naraz odpycha jeden przeciwnik. Doskok po odepchnięciu nie kosztuje go staminy i nie czeka na zegar puli.
- Liczby: `ustawienia.ini`, sekcja `[napieranie]` (`pewne_po = 0` wyłącza). Kod: `Dummy::TrackPress`, `EnemyPool::UpdateShove`, `Player::StartShove`, `PressRules.hpp`.

### Sanitariusz i Rzucacz butelek

Od pierwszego mini bossa w każdej zwykłej walce jest dodatkowo jeden z nich, a od drugiego losowo od jednego do trzech w dowolnej mieszance (np. dwóch Sanitariuszy i Rzucacz). Razem ze zwykłymi przeciwnikami jest ich najwyżej `max_przeciwnikow`. Na mapach bez areny przychodzą po tylu samo walkach (od 5. i od 9.). Na arenie z bossem ich nie ma. Mają podpis nad głową i krąg pod nogami, zielony albo pomarańczowy.

- **Sanitariusz** co 4 s leczy o 12% życia wszystkich innych przeciwników w zielonym kręgu (6,5 m). Trafienie w czasie zamachu przerywa leczenie. Trzyma się blisko rannych, a daleko od gracza. Walczy, gdy gracz go dopadnie albo gdy zostali sami Sanitariusze. Ma 80% życia zwykłego przeciwnika.
- **Rzucacz** staje 7–10 m od gracza, rzuca serię 3–5 butelek i biegnie w inne miejsce. Jest szybszy od biegnącego gracza, dopóki ten nie ma ulepszenia szybkości ruchu. Gdy graczowi skończą się naboje do wszystkich broni, sam podchodzi walczyć. Ma 60% życia zwykłego przeciwnika.
- Agresja: `agresja` w `[ai]` skraca przerwy między atakami wszystkich przeciwników i przyspiesza ich odpoczynek. `agresja` w `[boss]`, `[sanitariusz]` i `[rzucacz]` mnoży ją dla jednego typu. 1 = normalnie.
- Liczby są w `ustawienia.ini`, sekcje `[przeszkadzajki]`, `[sanitariusz]` i `[rzucacz]`, a ich broń do obrony (`strzykawka`, `butelka`) w `bronie.ini`. Kod: `src/Support.cpp` (co robią), `EnemyPool::SupportCount` (ilu przychodzi).

### Presja po kolejnych bossach

Każdy pokonany mini boss podnosi poziom presji o jeden, najwyżej do czwartego. Przed pierwszym bossem gra jest taka jak dotąd. Życie, obrażenia i tempo samych ciosów zwykłych przeciwników się nie zmieniają, więc zapowiedzi są tak samo czytelne. Na mapach bez areny poziom rośnie co tyle samo walk. Każdy poziom:

- zwiększa agresję o 25% (krótsze przerwy, szybszy odpoczynek, częstsze butelki i doskoki),
- sprawia, że przeciwnicy dobiegają bliżej, zamiast podchodzić krokiem,
- daje 15% więcej szans na drugi atak z daleka zaraz po pierwszym,
- daje każdemu przeciwnikowi 20% szans, że rzuci się na gracza, gdy ten się leczy, przeładowuje albo opadł z sił.

Mini boss oprócz życia i obrażeń ma przy każdym następnym spotkaniu także o 25% większą agresję (`nastepny_agresja` w `[boss]`), czyli krótsze przerwy między atakami specjalnymi. Presja nie dotyczy głównego bossa ani leczenia Sanitariusza. Liczby: `[presja]` w `ustawienia.ini`. Pod F1 klawisz P przełącza poziom (gwiazdka = ustawiony ręcznie, do nowej gry). Kod: `EnemyPool::Pressure`, `Dummy::SetPressure`.

### Boss i jego arena

Na mapie, która ma swoją arenę (na razie tylko kopalnia), po każdych czterech wygranych walkach zamiast następnej puli przeciwników pojawia się portal. Gra czeka, aż gracz sam w niego wejdzie. Napis z odległością pokazuje, gdzie jest, a gdy portal jest poza ekranem, strzałka przy brzegu mówi, w którą stronę się obrócić. Po pokonaniu bossa portal powrotny prowadzi z powrotem na mapę, do następnej zwykłej walki. Na arenę gracz wchodzi z pełnym zapasem apteczek. Wygrana z bossem działa jak każda runda (życie najwyżej do 50%, apteczka, amunicja), ale nie daje punktu umiejętności i nie liczy się do liczby przeciwników. Gdy gracz zginie na arenie, wraca na jej początek (znów z apteczkami), a boss odzyskuje całe życie.

Boss kopalni to **Przodownik**, burak górnik z kilofem: 3x życie, tyle samo staminy i 1,5x skupienie zwykłego przeciwnika oraz o połowę mniejsza szansa na ogłuszenie. Każdy następny boss w tej samej grze ma o 30% więcej życia i o 15% większe obrażenia niż pierwszy raz (drugi +30%, trzeci +60%). Strzał z każdej broni palnej zabiera mu tylko promil życia i nie ogłusza, ale odbiera mu skupienie: 25% na sekundę celnego ognia (`strzal_skupienie`, pistolet ok. 11% za trafienie, karabin 4%, strzelba do 27%). Bije zwykłymi ciosami jak każdy przeciwnik (gdy przychodzi na to pora, rezygnuje z obrony), a co kilka sekund używa jednego z trzech ataków specjalnych:

- **Cegły:** 5-10 rzutów co 0,5 s, każdy celuje od nowa. Bieg w bok, unik i blok działają.
- **Seria z góry:** 3-5 ciosów, każdy szybszy. Po uniku gracza doskakuje i powtarza cios. Kilof przebija blok jedną ręką, oburącz da się go zatrzymać.
- **Bączek:** po dwóch unikach w bok w ciągu 8 s. Kręci się 5-8 s z kilofem na całą długość rąk i idzie na gracza.

Trafienia nie przerywają tych ataków, robi to tylko parada albo ogłuszenie z modyfikatora.

Liczby są w `ustawienia.ini`, sekcja `[boss]` (F5 je wczytuje). Pod F1 klawisz B od razu otwiera portal.

Nowy boss albo arena innej mapy nie wymaga zmian w kodzie, dopóki wystarczą gotowe ataki (te trzy i ataki głównego bossa poniżej):

1. Arena to zwykła mapa z dodatku do Blendera, wyeksportowana do `assets/mapy/<mapa>/arena` (START = gracz, WROG = boss). Na ekranie wyboru mapy jest tylko wtedy, gdy ma wpis `<mapa>/arena` w `mapy.ini`; wtedy od razu zaczyna się walka z głównym bossem.
2. Boss to sekcja w `assets/bossowie.ini`: mapa, nazwa, model, broń, mnożniki i lista ataków. Gdy mapa ma ich kilku, gra losuje. Boss z `glowny = 1` się nie losuje, przychodzi na końcu.

### Główny boss kopalni i porażenie

**Elektryk** przychodzi na arenę zaraz po pokonanym Przodowniku, gdy gracz ma za sobą 20 walk (`glowny_po_walkach`): tyle punktów kosztuje droga do ostatniego węzła umiejętności bez odnóg. Zanim zacznie, gracz odzyskuje życie, amunicję i apteczki. Boss ma trzy fazy (300, 500 i 600 życia na ekranie), a po każdej wraca jedna apteczka. Między fazami przez 2,5 s się ładuje i jest nietykalny. Po śmierci gracza walka z nim zaczyna się od pierwszej fazy.

Pozycja **Arena: Elektryk** w wyborze mapy zaczyna od razu od tej walki i daje 20 punktów umiejętności do rozdania.

- **Porażenie:** cecha broni (`porazenie` w `bronie.ini`, kabel ma 20% szans przy każdym trafieniu, widać ją pod paskiem bossa). Porażony stoi i drga przez 2-3,3 s, traci całą staminę i jest wycieńczony. Trafienia porażenia nie skracają, a po nim przez 4 s nie da się porazić znowu. Sekcja `[porazenie]`.
- **Pioruny:** 3-8, każdy uderza w miejsce zaznaczone na ziemi, każdy następny szybciej. Blok ich nie zatrzymuje, trzeba zejść albo zrobić unik. Rosnące pole porażenia zostawia w fazie 1 ostatni, w fazie 2 co drugi, w fazie 3 każdy.
- **Cięcia:** doskok z ciosem z góry i trzy ciosy boczne, przed każdym poprawia kierunek.
- **Gdy gracz napiera:** odpycha go i strzela piorunem (50% szans na pole) albo odskakuje dwa razy i zostawia pole tam, gdzie wylądował po pierwszym skoku.
- **Torba** przy lewym biodrze to słaby punkt: strzał z celowania wyłącza porażanie na 10 s. Rzuca wtedy cegłami, a napierającego gracza odpycha i skacze za nim.

Liczby: `[boss]` w `ustawienia.ini`, fazy, torba i lista ataków w `bossowie.ini`. Kod: `Boss.cpp` (ataki), `Lightning.cpp` (pioruny i pola), `Player::Shock`, `EnemyPool::StartMainBoss`.

### Broń palna

Obrażenia, przerwa między strzałami i zasięg są w `bronie.ini`, a celność i prędkość ruchu w `ustawienia.ini`, sekcja `[strzelanie]`. Obie listy odświeża F5.

| Pistolet | Celność jednorącz | Celność oburącz | Prędkość jednorącz | Prędkość oburącz |
|---|---|---|---|---|
| stoi | 50% | 80% | – | – |
| idzie | 40% | 70% | zwykły chód | o 50% wolniej niż jednorącz |
| biegnie | 25% | 40% | zwykły bieg | o 30% wolniej niż jednorącz |
| celuje w miejscu | 75% | 90% | – | – |
| celuje i idzie | 75% | 80% | połowa zwykłego chodu | o 50% wolniej niż jednorącz |

- Celność to szansa trafienia, gdy przeciwnik jest na linii strzału. Bez celowania gra sama wybiera przeciwnika najbliżej kierunku patrzenia (`kat_bez_celowania`), z celowaniem liczy się celownik na środku ekranu.
- W ruchu broń jest stale wycelowana tam, gdzie celownik, a nogi idą w swoją stronę. Bieg do 95° od celownika to bieg przodem ze skręconym tułowiem, dalej postać biegnie tyłem (animacja biegu puszczona od końca). Kod: `Player::UpdateLocomotion`, `Player::TwistToAim`.
- Blok nie zatrzymuje kul, a ściany mapy tak. Strzały nie zużywają staminy. Nie ma wypadu, kopnięcie działa.
- Amunicja (`bronie.ini`: `magazynek`, `naboje`, `przeladowanie`, `po_jednym`): pistolet 18 i 5 magazynków, karabin 30 i 3 magazynki, strzelba 8 i 20 naboi, zawsze razem z załadowanymi. Po rundzie (cała pula pokonana) i po odrodzeniu gracza wszystko się uzupełnia. Niewystrzelone naboje nie przepadają. Strzelbę ładuje się po jednym naboju, strzał przerywa ładowanie. Unik, blok, kopnięcie i zmiana broni przerywają przeładowanie, trafienie tylko je wstrzymuje. Kod: `Player::UpdateReload`.
- Karabin (seria) i strzelba (8 kul w strzale) są zawsze trzymane oburącz i używają liczb dla chwytu oburącz.
- Nowa broń palna: `rodzaj = palna` w `bronie.ini`. Model ma chwyt w (0,0,0), w Blenderze lufę w -Y i górę w +Z. Pozę rąk liczy gra (`Player::ApplyGunPose`), animacji nie trzeba.
- Kod: `src/Shooting.cpp` (trafienia), `include/GunRules.hpp` (celność i prędkości), `src/WeaponWheel.cpp` (koło broni).

### Mapy z Blendera

Mapę układa się w Blenderze, a gra składa ją z klocków. Klocek (kamienica, latarnia, odcinek toru) to jeden plik `.glb`, wczytany raz i rysowany w wielu miejscach. Układ to lista w `assets/mapy/<nazwa>/uklad.mapa`. Mapę wybiera się w menu po wyborze postaci (`src/MapMenu.cpp`). Każdy folder z `uklad.mapa` pojawia się tam sam. Nazwę i kolejność ustala dział `[nazwy]` w [assets/mapy/mapy.ini](assets/mapy/mapy.ini), a obrazek to `podglad.png` w folderze mapy. `mapa = ` w tym pliku to mapa zaznaczona na początku (puste = zielona arena). F5 wczytuje bieżącą mapę od nowa, a gdy `mapa = ` się zmieniło (robi to eksport z Blendera), przełącza na nową.

Dodatek: `blender_plugins/claude_workdir/addons/claude_onionslasher_mapa.py`, panel N > OnionSlasher > Mapa.

1. Nowy plik .blend i **Przygotuj plik mapy**: powstają kolekcje `MAPA` (to, co w grze) i `KLOCKI` (wzory). 1 jednostka = 1 m, postać ma ok. 2 m.
2. Zaznacz obiekty i kliknij **Zrób klocek z zaznaczonych**. Kopie rozstawiaj przez Alt+D. Zwykły obiekt w `MAPA` też działa, a jego kopie to nadal jeden klocek.
3. Kolizje: przycisk **Pudełko** albo **Walec** dla zaznaczonych. Niewidoczne ściany: **Ściana** (postacie i kamera) i **Granica** (tylko postacie). Ściana włożona do klocka działa w każdej jego kopii.
4. Znaczniki **Start** i **Wróg** (najlepiej co najmniej 6). Nowi przeciwnicy pojawiają się na najbliższych, nie bliżej niż 5 m od gracza.
5. **Eksportuj mapę**, potem F5 w grze.

- Ziemia jest płaska, na wysokości 0. Schodów, ramp i wchodzenia na przedmioty jeszcze nie ma.
- Materiał to jeden kolor albo jedna tekstura. Materiały proceduralne dostają kolor z Viewport Display, a panel o tym ostrzega.
- Przeciwnicy obchodzą pojedyncze przeszkody najkrótszą stroną. Z zaułka w kształcie U mogą nie wyjść.
- Obiekt między kamerą a graczem robi się półprzezroczysty (także kamienie i krzaki na zielonej arenie). Jak bardzo, mówi `krycie_przeszkod` w `[gra]`: 0 = niewidoczny, 1 = wyłączone. Kamerę przysuwają już tylko budynki (szersze niż 3,5 m) i niewidoczne ściany, przy `krycie_przeszkod = 1` także auta, kiosk i tramwaj. Kod: `src/SeeThrough.cpp`.
- Kolor nieba i mgłę ustawia się osobno dla każdej mapy w panelu dodatku (Niebo, Mgła od / do). Dalej niż koniec mgły gra nic nie rysuje.
- Mapa `kopalnia`: plac między budynkami, w tle szyby, taśmociągi i hałdy, wzorowane na kopalniach Bobrek, Centrum i Rozbark. Skrypt: `claude_workdir/maps/kopalnia/build_kopalnia.py`.
- Mapa `remiza`: podwórze i ulica przed ceglaną remizą OSP w zmyślonym śląskim miasteczku, wokół małe domy. Przed bramą garażu stoi wóz strażacki Jelcz 002 na podwoziu Star 25. Skrypty: `claude_workdir/maps/remiza/build_remiza.py` i `claude_workdir/maps/woz_strazacki/build_woz.py`.
- Kod: `src/GameMap.cpp`.

### Dźwięki

Głośności są w [assets/dzwieki/dzwieki.ini](assets/dzwieki/dzwieki.ini) (też działa F5): na górze `calosc`, `efekty`, `glosy` i `menu`, niżej każde zdarzenie osobno. `calosc = 0` wycisza grę.

- Nowa wersja dźwięku: dodaj plik WAV, OGG albo MP3 do `assets/dzwieki/` i dopisz go po przecinku w `pliki`. Gra losuje jeden z listy.
- Nowa broń używa wspólnych dźwięków `[zamach]`, `[trafienie]` i `[blok]`. Własne daje sekcja z nazwą broni, np. `[zamach_miecz]`.
- Kroki grają wtedy, gdy stopa postaci staje na ziemi w animacji.
- Muzyka: listy utworów do menu i do walki, głośność i czas przejścia są w [assets/muzyka/muzyka.ini](assets/muzyka/muzyka.ini) (też działa F5). Nowy utwór: wrzuć plik OGG, MP3 albo WAV do `assets/muzyka/`, dopisz go w `pliki` i podaj autora w `AUTORZY.txt`. Dwa utwory są na CC BY 3.0, więc ten plik musi być dołączony do gry. Kod: `src/Music.cpp`.
- Kod: `src/Audio.cpp` (odtwarzanie), `src/GameSounds.cpp` (które zdarzenie gra który dźwięk).

### Fizyka bandany i włosów

Kości o nazwach `fiz_<rodzaj>_<łańcuch>_<numer>` (np. `fiz_opaska_1_0`) poruszają się w grze sprężynami, w każdej postaci (`src/SpringBones.cpp`). Sztywność, tłumienie i pozostałe liczby dla rodzajów są w [assets/fizyka.ini](assets/fizyka.ini) (też działa F5). Kości i wagi dodaje w Blenderze `blender_plugins/claude_workdir/lib/claude_fizyka.py`.

## Budowanie

Wymagania: CMake 3.26+, MinGW-w64 (g++, C++17), internet przy pierwszej konfiguracji (CMake pobiera raylib 6.2).

```sh
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j 8
./build/OnionSlasher.exe
```

### VS Code

- **Ctrl+Shift+B** – konfiguracja i build (`build/`)
- **Run and Debug** – trzy konfiguracje:
  - **Debug app** – build Debug pod gdb,
  - **Release (Windows) - build, package ZIP and run** – tworzy `dist/OnionSlasher-windows.zip`,
  - **Release (Web) - build, package ZIP and run in browser** – tworzy `dist/OnionSlasher-web.zip` i otwiera grę w Edge.

## Wydanie na Windows

```sh
cmake -S . -B build-release -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target dist
```

Wynik: `dist/OnionSlasher-windows.zip` (exe + assets + README). Release to samo okno gry (bez konsoli) i statycznie zlinkowany exe – działa bez DLL-i MinGW.

## Wydanie w przeglądarce (itch.io)

### Co zainstalować (jednorazowo)

1. **Python 3.8+** (do instalacji emsdk) – w instalatorze zaznacz *Add python.exe to PATH* i wyłącz aliasy Microsoft Store dla `python.exe`.
2. **Git**.
3. **Emscripten SDK** w ścieżce bez spacji i polskich znaków (domyślnie `D:\tools\emsdk`):

   ```bat
   git clone https://github.com/emscripten-core/emsdk.git D:\tools\emsdk
   cd D:\tools\emsdk
   emsdk install latest
   emsdk activate latest
   ```

   Jeśli emsdk jest gdzie indziej, ustaw zmienną środowiskową `EMSDK`.
4. **Ninja** (zwykle jest w paczce MinGW-w64).

[scripts/emsdk.bat](scripts/emsdk.bat) sam ustawia środowisko emsdk dla każdego polecenia.

### Budowanie

```bat
scripts\emsdk.bat emcmake cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release
scripts\emsdk.bat cmake --build build-web --target dist
scripts\emsdk.bat emrun --no_browser --port 6931 dist\OnionSlasher-web
```

Ostatnie polecenie udostępnia grę pod http://localhost:6931 (przeglądarka nie uruchomi `.wasm` z `file://`).

### Na itch.io

1. *Create new project* → *Kind of project*: **HTML**.
2. Wgraj `dist/OnionSlasher-web.zip` i zaznacz **This file will be played in the browser**.
3. *Embed options*: najlepiej rozmiar **1280 × 720** (gra skaluje się do każdego rozmiaru w proporcji 16:9) i przycisk pełnego ekranu.
4. Opcjonalnie wgraj `dist/OnionSlasher-windows.zip` jako wersję do pobrania.

### Różnice w przeglądarce

- Mysz jest przechwytywana dopiero po kliknięciu – gra czeka z napisem „Kliknij, aby grac”. **Esc** zwalnia mysz i wstrzymuje grę.
- Menu (drugie Esc) ma tylko język i sterowanie, bo rozmiar ustala strona. F5 przeładowuje stronę (ustawienia są wbudowane w paczkę – zmienia się je przed buildem).
- Język i postać są zapamiętywane w `localStorage` przeglądarki.
