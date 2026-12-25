#pragma once

#include <raylib.h>
#include <fstream>
#include <string>

#include "GameInput.hpp"

class Player;

// Rejestrator walki gracza: plik tekstowy w folderze logi obok gry, jeden na rozgrywkę (zostaje 10 ostatnich).
// Wiersz powstaje, gdy coś się zmieni: przyciski, kierunek gałki, co stało się z wciśniętym atakiem, jaka animacja
// ruszyła i w jakim tempie, stamina, wycieńczenie, ogłuszenie. Miejsca do sprawdzenia mają na początku "!!",
// a F2 w grze wstawia znacznik. Włącznik: rejestr_walki w ustawienia.ini, sekcja [gra]. W przeglądarce nie działa.
class CombatLog {
public:
    ~CombatLog() { Close(); }
    void SetEnabled(bool on, Player& player);  // plik powstaje przy pierwszym włączeniu
    void Close();                              // dopisuje podsumowanie
    bool IsOn() const { return file_.is_open(); }
    const std::string& Path() const { return path_; }

    // Co klatkę, po rozliczeniu trafień. gamepad = -1: bez pada; wheel = otwarte koło broni
    void Frame(Player& player, const InputState& in, int gamepad, bool wheel, int round, float realDt);
    void Mark();  // F2

private:
    std::ofstream file_;
    std::string path_;
    double time_ = 0.0;
    int marks_ = 0;

    // poprzednia klatka
    std::string stick_, buttons_, weapon_;
    bool exhausted_ = false, stunned_ = false, bounced_ = false, wheel_ = false, twoHands_ = false, alive_ = true;
    int round_ = -1;

    // bieżący cios
    std::string strike_;
    int swing_ = -1;
    float strikeTime_ = 0.0f, slowTime_ = 0.0f, tempo_ = 0.0f, worstFrame_ = 0.0f;
    float bestTempo_ = 0.0f;  // najszybsze tempo tej broni i chwytu, do porównania

    int strikes_ = 0, presses_ = 0, lost_ = 0, slow_ = 0, mismatched_ = 0;

    void Line(const Player& player, const std::string& text, bool warn = false);
    void EndStrike(const Player& player);
};
