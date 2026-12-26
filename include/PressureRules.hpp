#pragma once

// Presja: po każdym pokonanym mini bossie zwykli przeciwnicy i Rzucacz atakują śmielej (ustawienia.ini, [presja]).
// Nie zmienia życia, obrażeń ani tempa samych ciosów, więc zapowiedzi są tak samo czytelne, a ulepszenia gracza
// czuć w pełni. Mini boss ma z tego poziomu tylko agresję ([boss] nastepny_agresja), główny boss nic,
// a leczenia Sanitariusza presja nie przyspiesza.
// Poziom liczy EnemyPool::Pressure, a używa go Dummy::SetPressure i EnemyPool::UpdateRanged.
struct PressureRules {
    float maxLevel = 4.0f;       // 0 = bez presji
    // o tyle na każdy poziom:
    float aggression = 0.25f;    // dodane do mnożnika agresji
    float runCloser = 1.25f;     // m bliżej od [ai] dystans_biegu: dobiega zamiast iść
    float together = 15.0f;      // % więcej szans na drugi atak z daleka zaraz po pierwszym
    float punish = 20.0f;        // % szans każdego przeciwnika, że wykorzysta leczenie, przeładowanie albo wycieńczenie gracza
    float punishTime = 2.5f;     // s, przez które wtedy biegnie i chce uderzyć
};
