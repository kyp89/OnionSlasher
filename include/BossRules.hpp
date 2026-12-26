#pragma once

// Walka z bossem: liczby wspólne dla wszystkich bossów. ustawienia.ini, sekcja [boss].
// Kto jest bossem której mapy, jaki ma model, broń i które ataki, mówi assets/bossowie.ini (Boss.hpp).
struct BossRules {
    float fightsPerPortal = 4.0f;             // co tyle walk pojawia się portal na arenę bossa (0 = nigdy)
    float stunChance = 50.0f;                 // % szans na ogłuszenie, które ma zwykły przeciwnik (50 = dwa razy mniejsze)
    float freshAfterDeath = 1.0f;             // 1 = po śmierci gracza boss wraca do pełnego życia
    float nextHealth = 30.0f;                 // % życia więcej przy każdym kolejnym spotkaniu z bossem w tej samej grze
    float nextDamage = 15.0f;                 // to samo dla obrażeń wszystkich jego ataków
    float nextAggression = 25.0f;             // i dla agresji, najwyżej [presja] poziom_max razy
    float bulletHealth = 0.1f;                // % pełnego życia bossa, tyle zabiera strzał z każdej broni (0 = jak u zwykłego przeciwnika)
    float bulletFocus = 25.0f;                // % pełnego skupienia bossa za sekundę celnego ognia, więc wolniejsza broń zabiera więcej jednym strzałem
    float aggression = 1.0f;                  // razy [ai] agresja: tyle razy częściej atakuje, zwykłymi ciosami i specjalnie
    float pauseMin = 3.0f, pauseMax = 5.5f;   // s zwykłej walki między atakami specjalnymi

    // Cegły: seria rzutów, każdy w miejsce, w którym gracz jest w chwili rzutu
    float bricksMin = 5.0f, bricksMax = 10.0f;
    float brickEvery = 0.5f;                  // s między rzutami
    float brickSpeed = 14.0f;                 // m/s
    float brickDamage = 0.5f;                 // ile życia zabiera
    float brickLead = 0.2f;                  // jaką część ruchu gracza bierze pod uwagę: 0 = rzuca tam, gdzie stoi, 1 = tam, gdzie dobiegnie
    float brickFrom = 5.0f;                   // m od gracza: z tej odległości i dalej wybiera cegły, bliżej serię

    // Seria ciosów z góry: każdy następny szybszy, po uniku gracza doskakuje i bije jeszcze raz
    float chopsMin = 3.0f, chopsMax = 5.0f;
    float chopSpeed = 1.0f;                   // tempo pierwszego ciosu (razy szybkość broni)
    float chopFaster = 1.25f;                 // każdy następny tyle razy szybszy
    float chopDamage = 0.6f;                  // mnożnik obrażeń broni
    float chopRetries = 3.0f;                 // tyle razy w serii ponawia cios, przed którym gracz uskoczył
    float chopLeapWindup = 0.3f;              // s przysiadu przed doskokiem w serii
    float chopLeapFlight = 0.4f;              // s lotu
    float chopLeapMax = 7.0f;                 // m, najdłuższy doskok

    // Bączek: kręci się z bronią na całą długość rąk i idzie na gracza
    float spinMin = 5.0f, spinMax = 8.0f;     // s
    float spinWindup = 0.7f;                  // s zamachu, zanim się rozkręci
    float spinTurn = 0.75f;                   // s na jeden obrót
    float spinSpeed = 2.4f;                   // m/s
    float spinDamage = 0.5f;                  // mnożnik obrażeń broni, najwyżej jedno trafienie na obrót
    float spinDodges = 2.0f;                  // tyle uników gracza w bok...
    float spinMemory = 8.0f;                  // ...w tylu sekundach uruchamia bączka

    // --- główny boss mapy (glowny = 1 w bossowie.ini) ---
    float mainAfter = 20.0f;                  // po tylu walkach zaraz po mini bossie przychodzi główny (0 = nigdy)
    float phaseTime = 2.5f;                   // s między fazami: stoi, ładuje się i jest nietykalny
    float bagLock = 10.0f;                    // s bez porażania po strzale w torbę

    // Pioruny: każdy uderza w miejsce zaznaczone na ziemi, każdy następny szybciej
    float boltsMin = 3.0f, boltsMax = 8.0f;
    float boltEvery = 1.1f;                   // s między pierwszymi dwoma
    float boltFaster = 1.13f;                 // każda następna przerwa tyle razy krótsza
    float boltWarn = 0.8f;                    // s od zaznaczenia miejsca do uderzenia; skraca się razem z przerwami
    float boltRadius = 0.9f;                  // m
    float boltDamage = 0.8f;
    float boltLead = 0.25f;                   // jaką część ruchu gracza bierze pod uwagę

    // Pole porażenia, które zostaje po piorunie: rośnie, potem gaśnie
    float fieldFrom = 0.7f, fieldTo = 2.2f;   // m, promień na początku i na końcu
    float fieldGrow = 2.5f;                   // s rośnięcia
    float fieldLife = 6.0f;                   // s od początku do zniknięcia
    float fieldDamage = 0.3f;                 // co fieldTick; za każdym razem może też porazić
    float fieldTick = 0.6f;

    // Doskok z ciosem z góry i ciosy boczne, przed każdym poprawia kierunek
    float slashes = 3.0f;
    float slashSpeed = 1.1f;                  // tempo, razy szybkość broni
    float slashDash = 1.8f;                   // m, najdłuższy doskok do gracza w każdym ciosie bocznym (0 = bije z miejsca)
    float slashDamage = 0.7f;                 // mnożnik obrażeń broni, także ciosu z doskoku

    float repelField = 50.0f;                 // % szans, że piorun po odepchnięciu gracza zostawi pole
};
