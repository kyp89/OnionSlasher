#pragma once

// Porażenie prądem: postać stoi, drga i nic nie może zrobić, a stamina spada do zera (wycieńczenie).
// Trafienia go nie skracają. ustawienia.ini, sekcja [porazenie].
// Szansa jest cechą broni: "porazenie" w bronie.ini. Broń bez tego wpisu nie poraża.
struct ShockRules {
    float timeMin = 2.0f, timeMax = 3.3f;  // s, losowo z tego zakresu
    float rest = 4.0f;                     // s po porażeniu, przez które nie da się porazić znowu
};
