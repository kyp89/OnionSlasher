#pragma once

#include <deque>
#include <string>
#include <vector>

#include "BossRules.hpp"
#include "GameInput.hpp"
#include "PressRules.hpp"
#include "RangedRules.hpp"

class Player;

// Jeden boss z pliku assets/bossowie.ini: czyj model, jaka broń, na której mapie i które ataki.
// Nowy boss tej samej mapy albo boss nowej mapy to nowa sekcja w tym pliku. Mapa potrzebuje do tego swojej
// areny: folderu assets/mapy/<mapa>/arena (zwykła mapa z dodatku do Blendera). Bez niej portal się nie pojawia.
struct BossDef {
    std::string id;               // nazwa sekcji
    std::string map;              // folder mapy, np. "kopalnia"
    std::string namePl, nameEn;   // na pasku życia (bez polskich znaków)
    std::string model, weapon;    // plik w assets/, nazwa sekcji z bronie.ini
    float hp = 3.0f, stamina = 1.0f, focus = 1.5f;  // razy tyle, co zwykły przeciwnik
    float size = 1.25f;           // wielkość względem zwykłej postaci
    bool bricks = false, chops = false, spin = false;
    bool bolts = false, slashes = false, repel = false;
    // Główny boss mapy: nie losuje się z innymi, przychodzi zaraz po mini bossie, gdy gracz ma za sobą dość walk
    bool isMain = false;
    std::vector<float> phases;    // życie w kolejnych fazach (jak "zycie" w ustawienia.ini). Puste = jedna faza, z hp
    // Torba, w którą można strzelić: środek w układzie modelu (przód +Z, lewa ręka +X, jednostki Blendera) i promień
    Vector3 bag{0.0f, 0.0f, 0.0f};
    float bagRadius = 0.0f;       // 0 = nie ma

    const char* Name() const;
};

std::vector<BossDef> LoadBosses(const std::string& iniPath);

// Ataki specjalne bossa. Między nimi walczy jak zwykły przeciwnik (Dummy), tylko trudniej go ogłuszyć.
//  - cegły: seria rzutów co pół sekundy, każdy celuje od nowa
//  - seria z góry: ciosy coraz szybsze; po uniku gracza doskakuje i powtarza cios
//  - bączek: gdy gracz kilka razy uskoczył w bok
// Atak specjalny przerywa tylko parada albo ogłuszenie z modyfikatora gracza.
//  - pioruny: kilka, coraz szybszych; część zostawia pole porażenia: w fazie 1 ostatni, w 2 co drugi, w 3 każdy
//  - ciecia: doskok z ciosem z góry i ciosy boczne, każdy z lekkim doskokiem za graczem
//  - odpychanie: gdy gracz napiera. Odpycha go i strzela piorunem albo odskakuje dwa razy i zostawia pole
// Boss z torbą traci porażanie, gdy gracz w nią strzeli (BreakBag). Zamiast piorunów rzuca wtedy cegłami,
// a napierającego gracza odpycha i skacze za nim.
struct ShockOrder {  // co mają zrobić pioruny (Lightning)
    enum Kind { Bolt, Field, CancelBolts, PowerOff } kind;
    Vector3 at{0.0f, 0.0f, 0.0f};
    float delay = 0.0f;   // s do uderzenia
    bool field = false;   // zostawia pole
};

class BossBrain {
public:
    float aggression = 1.0f;  // tyle razy szybciej mijają przerwy między atakami
    enum class Move { None, Bricks, Chops, Spin, Bolts, Slashes, Repel };

    void Reset(const BossRules& rules);
    // Klatka bossa. true = trwa atak specjalny, wtedy in i yaw (kierunek patrzenia) są stąd, a nie z Dummy.
    // waypoint: dokąd iść, żeby obejść przeszkodę na drodze do gracza; nullptr = droga wolna
    bool Update(Player& me, const Player& target, const BossDef& def, const BossRules& rules, const Vector3* waypoint,
                InputState& in, float& yaw, float dt);
    void Cancel(Player& me, const BossRules& rules);
    void Force(Move move) { forced_ = move; }  // testy: następny atak specjalny to ten, od razu

    Move Current() const { return move_; }
    const RangedRules& Throwing() const { return throw_; }  // rzut cegłą, dla Bottles
    std::vector<ShockOrder> TakeOrders() { std::vector<ShockOrder> o; o.swap(orders_); return o; }
    void SetPhase(int phase) { phase_ = phase; }                                  // od 0
    void SetPressed(bool on, const PressRules& rules) { pressed_ = on; press_ = rules; }  // gracz za długo napiera

    // Torba
    void BreakBag(const BossRules& rules) { lock_ = rules.bagLock; orders_.push_back({ShockOrder::PowerOff}); }
    bool BagBroken() const { return lock_ > 0.0f; }
    float BagLeft() const { return lock_; }
    void UpdateBag(float dt) { lock_ = lock_ > dt ? lock_ - dt : 0.0f; }
    int SideDodges() const { return (int)sideDodges_.size(); }

private:
    Move move_ = Move::None;
    Move last_ = Move::None;
    Move forced_ = Move::None;
    float wait_ = 3.0f;            // s do następnego ataku specjalnego
    int left_ = 0;                 // rzuty albo ciosy, które zostały
    float stuck_ = 0.0f;           // s bez postępu w ataku
    RangedRules throw_, leap_;

    bool threw_ = false, hopped_ = false;
    float sinceThrow_ = 0.0f;

    float chopSpeed_ = 1.0f;
    int retries_ = 0;
    bool striking_ = false, dodged_ = false;

    // Pioruny, cięcia, odpychanie
    std::vector<ShockOrder> orders_;
    float lock_ = 0.0f;            // s do naprawy torby
    int phase_ = 0;
    bool pressed_ = false;
    PressRules press_;
    int fired_ = 0;                // który piorun z serii teraz
    int step_ = 0;                 // etap ataku
    float every_ = 1.0f;           // s między piorunami
    bool wasLocked_ = false, hops_ = false, around_ = false, moving_ = false, fromLeft_ = false;

    // Uniki gracza w bok
    float now_ = 0.0f;
    std::deque<float> sideDodges_;
    bool wasDodging_ = false;
    float dodgeAge_ = -1.0f;
    void WatchDodges(const Player& me, const Player& target, const BossRules& rules, float dt);

    void Cast(Player& me, const Player& target, float warn, bool field, bool again, const BossRules& rules);
    void Bolts(Player& me, const Player& target, float dist, const BossRules& rules, InputState& in, float dt);
    void Slashes(Player& me, const Player& target, float dist, bool reachable, const BossRules& rules, InputState& in);
    void Repel(Player& me, const Player& target, const BossRules& rules, InputState& in);
    void Begin(Move move, const BossRules& rules);
    void Finish(Player& me, const BossRules& rules);
    void Bricks(Player& me, float dist, const BossRules& rules, InputState& in, float dt);
    void Chops(Player& me, const Player& target, float dist, bool reachable, const BossRules& rules, InputState& in, float dt);
};
