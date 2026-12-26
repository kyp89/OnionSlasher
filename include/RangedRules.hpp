#pragma once

// Ataki dystansowe przeciwników: rzut butelką i atak z doskoku. Liczby z ustawienia.ini, sekcja [dystans].
// Kto i kiedy atakuje, wybiera EnemyPool::UpdateRanged, ruchy robi Player, a butelki w locie Bottles.
struct RangedRules {
    float pauseMin = 6.0f, pauseMax = 11.0f;  // s między atakami dystansowymi, wspólne dla całej puli
    float secondChance = 12.0f;               // % szans, że zaraz po jednym zaatakuje następny
    float leapChance = 60.0f;                 // % doskoków, gdy z tej odległości można też rzucić
    float backOffAfter = 2.0f;                // s bez okazji, po których jeden przeciwnik sam odchodzi od gracza (0 = nigdy)

    // Butelka
    float throwMin = 4.0f, throwMax = 12.0f;  // m od gracza
    float throwWindup = 0.6f;                 // s zamachu, zanim butelka wyleci z dłoni
    float bottleSpeed = 12.0f;                // m/s
    float bottleDamage = 0.7f;
    float throwCost = 8.0f;                   // staminy
    float lead = 0.0f;                        // cegły bossa: jaką część ruchu gracza uwzględnia celowanie

    // Doskok
    float leapMin = 4.0f, leapMax = 5.0f;     // m od gracza
    float leapWindup = 0.5f;                  // s przysiadu z bronią nad głową
    float leapFlight = 0.5f;                  // s lotu
    float leapDamage = 2.5f;                  // mnożnik obrażeń broni
    float leapCost = 20.0f;                   // staminy
    float leapPierces = 1.0f;                 // 1 = blok jedną ręką nie zatrzyma doskoku (jak broni dwuręcznej)
};
