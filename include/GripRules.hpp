#pragma once

// Tryb dwuręczny broni jednoręcznej (Trójkąt / F): mnożniki liczb z bronie.ini, wspólne dla gracza i przeciwników.
// Ma wypadać między chwytem jednoręcznym a bronią dwuręczną. Liczby: assets/ustawienia.ini, sekcja [dwurecz].
struct GripRules {
    float damage  = 1.35f;
    float speed   = 0.8f;
    float stamina = 1.3f;
    float focus   = 1.4f;  // skupienie odbierane przeciwnikowi
};
