#pragma once

// Przeszkadzajki: Sanitariusz i Rzucacz butelek. Liczby z ustawienia.ini, sekcje [przeszkadzajki], [sanitariusz] i [rzucacz].
// Kiedy przychodzą, wybiera EnemyPool::NextPool, a co robią, SupportBrain (Support.hpp).
struct SupportRules {
    float afterFirst = 1.0f;     // ilu w walce po pierwszym mini bossie (dokładnie tylu)
    float afterSecond = 3.0f;    // po drugim: losowo od 1 do tylu, w dowolnej mieszance
    float chance = 100.0f;       // % walk, w których w ogóle się pojawiają

    // Sanitariusz
    float medicAggression = 1.0f;  // razy [ai] agresja: jak często leczy i bije
    float medicHealth = 0.8f;      // mnożnik życia zwykłego przeciwnika
    float medicSpeed = 1.0f;       // mnożnik jego prędkości ruchu
    float healRadius = 6.5f;       // m
    float healAmount = 0.12f;      // część maks. życia każdego leczonego
    float healEvery = 4.0f;        // s
    float healWindup = 0.9f;       // s zamachu; trafienie w tym czasie go przerywa
    float medicFlee = 4.5f;        // m: gdy gracz jest bliżej, odchodzi
    float medicFight = 2.6f;       // m: gdy gracz go dopadnie, broni się bronią
    float medicFightTime = 3.0f;   // s, tyle walczy, zanim znowu spróbuje odejść

    // Rzucacz
    float throwerAggression = 1.0f;  // razy [ai] agresja: krótsze przerwy przed serią i między butelkami
    float throwerHealth = 0.6f;
    float throwerSpeed = 1.4f;     // 1.25 = tak szybki jak gracz bez ulepszeń (playerMoveSpeedBuff)
    float bottlesMin = 3.0f, bottlesMax = 5.0f;  // w serii
    float bottleEvery = 0.55f;     // s między butelkami
    float throwerPause = 0.7f;     // s od dobiegnięcia do pierwszego zamachu
    float bottleSpeed = 13.0f;     // m/s
    float bottleDamage = 0.5f;     // ile życia zabiera jedna
    float bottleLead = 0.25f;      // 0 = rzuca tam, gdzie gracz stoi, 1 = tam, gdzie dobiegnie
    float throwerNear = 7.0f, throwerFar = 10.0f;  // m od gracza: stąd rzuca
    float throwerFlee = 5.0f;      // m: gdy gracz jest bliżej, przerywa serię i ucieka
};
