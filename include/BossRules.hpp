#pragma once

// Walka z bossem: liczby wspólne dla wszystkich bossów. ustawienia.ini, sekcja [boss].
// Kto jest bossem której mapy, jaki ma model, broń i które ataki, mówi assets/bossowie.ini (Boss.hpp).
struct BossRules {
    float fightsPerPortal = 4.0f;             // co tyle walk pojawia się portal na arenę bossa (0 = nigdy)
    float stunChance = 50.0f;                 // % szans na ogłuszenie, które ma zwykły przeciwnik (50 = dwa razy mniejsze)
    float freshAfterDeath = 1.0f;             // 1 = po śmierci gracza boss wraca do pełnego życia
    float nextHealth = 30.0f;                 // % życia więcej przy każdym kolejnym spotkaniu z bossem w tej samej grze
    float nextDamage = 15.0f;                 // to samo dla obrażeń wszystkich jego ataków
    float bulletHealth = 0.1f;                // % pełnego życia bossa, tyle zabiera strzał z każdej broni (0 = jak u zwykłego przeciwnika)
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
};
