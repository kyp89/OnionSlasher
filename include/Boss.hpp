#pragma once

#include <deque>
#include <string>
#include <vector>

#include "BossRules.hpp"
#include "GameInput.hpp"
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

    const char* Name() const;
};

std::vector<BossDef> LoadBosses(const std::string& iniPath);

// Ataki specjalne bossa. Między nimi walczy jak zwykły przeciwnik (Dummy), tylko trudniej go ogłuszyć.
//  - cegły: seria rzutów co pół sekundy, każdy celuje od nowa
//  - seria z góry: ciosy coraz szybsze; po uniku gracza doskakuje i powtarza cios
//  - bączek: gdy gracz kilka razy uskoczył w bok
// Atak specjalny przerywa tylko parada albo ogłuszenie z modyfikatora gracza.
class BossBrain {
public:
    enum class Move { None, Bricks, Chops, Spin };

    void Reset(const BossRules& rules);
    // Klatka bossa. true = trwa atak specjalny, wtedy in i yaw (kierunek patrzenia) są stąd, a nie z Dummy.
    // reachable: na drodze do gracza nic nie stoi
    bool Update(Player& me, const Player& target, const BossDef& def, const BossRules& rules, bool reachable,
                InputState& in, float& yaw, float dt);
    void Cancel(Player& me, const BossRules& rules);
    void Force(Move move) { forced_ = move; }  // testy: następny atak specjalny to ten, od razu

    Move Current() const { return move_; }
    const RangedRules& Throwing() const { return throw_; }  // rzut cegłą, dla Bottles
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

    // Uniki gracza w bok
    float now_ = 0.0f;
    std::deque<float> sideDodges_;
    bool wasDodging_ = false;
    float dodgeAge_ = -1.0f;
    void WatchDodges(const Player& me, const Player& target, const BossRules& rules, float dt);

    void Begin(Move move, const BossRules& rules);
    void Finish(Player& me, const BossRules& rules);
    void Bricks(Player& me, float dist, const BossRules& rules, InputState& in, float dt);
    void Chops(Player& me, const Player& target, float dist, bool reachable, const BossRules& rules, InputState& in, float dt);
};
