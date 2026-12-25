#pragma once

// Odpychanie napierającego gracza. Liczby z ustawienia.ini, sekcja [napieranie].
// Napieranie = gracz z bliska bez dłuższych przerw atakuje tego samego przeciwnika. Liczy je Dummy, a komu
// i kiedy wolno odepchnąć i skoczyć zaraz potem, pilnuje EnemyPool::UpdateShove.
struct PressRules {
    float from = 1.0f;       // s napierania, od których przeciwnik może odepchnąć
    float full = 5.0f;       // s, po których odpycha na pewno; szansa rośnie między nimi równo (0 = nigdy nie odpycha)
    float range = 3.0f;      // m: ciosy z tej odległości liczą się jako napieranie
    float gap = 1.5f;        // s bez ciosu, po których gracz przestaje napierać (licznik spada)
    float push = 2.8f;       // m, na tyle odpycha
    float windup = 0.22f;    // s zamachu, przez które da się uskoczyć
    float leapChance = 100;  // % szans na doskok zaraz po odepchnięciu
};
