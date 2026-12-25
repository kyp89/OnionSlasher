#pragma once

#include "Skills.hpp"

#include <functional>

// Okno drzewka umiejętności. Gra pod nim stoi. Pojawia się samo po rundzie, w trakcie gry otwiera je K
// albo krzyżak w dół.
//  - onTake: po każdym wykupionym punkcie (nałożenie bonusów na gracza),
//  - drawScene: tło (świat gry),
//  - inputDelay: s, przez które okno nie reaguje; wyskakuje w walce, więc wciśnięty akurat atak nic nie kupi.
// Zwraca false, gdy zamknięto okno gry.
bool RunSkillMenu(SkillTree& tree, const std::function<void()>& onTake, const std::function<void()>& drawScene,
                  float inputDelay = 0.0f);
