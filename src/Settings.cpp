#include "Settings.hpp"

#include "Dummy.hpp"
#include "Lang.hpp"
#include "Player.hpp"

#include <raylib.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace {
std::string Trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    const size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

// Parametry postaci - te same dla gracza i przeciwnika (osobne sekcje)
void BindCharacter(std::vector<std::pair<const char*, std::pair<float*, const char*>>>& out, Player& p)
{
    auto add = [&](const char* k, float* v, const char* c) { out.push_back({k, {v, c}}); };
    add("predkosc_chodu",        &p.walkSpeed,        "m/s do przodu (razy baseMoveSpeed)");
    add("predkosc_boki_tyl",     &p.strafeSpeed,      "m/s na boki i do tyłu (razy baseMoveSpeed)");
    add("predkosc_biegu",        &p.runSpeed,         "m/s (razy baseMoveSpeed)");
    add("spowolnienie_atak",     &p.attackMoveFactor, "mnożnik prędkości w trakcie ataku");
    add("spowolnienie_blok",     &p.blockMoveFactor,  "mnożnik prędkości w trakcie bloku");
    add("przyspieszenie",        &p.acceleration,     "jak szybko dochodzi do docelowej prędkości");
    add("szybkosc_obrotu",       &p.turnSpeed,        "rad/s");
    add("grawitacja",            &p.gravity,          "m/s^2");
    add("sila_skoku",            &p.jumpVelocity,     "m/s (czas lotu dopasowany do animacji przy 6.5)");
    add("unik_dystans",          &p.dodgeDistance,    "m");
    add("unik_wysokosc",         &p.dodgeHop,         "m");
    add("przewrot_dystans",      &p.rollDistance,     "m (drugi szybki unik z kierunkiem, tylko postacie z animacją przewrotu)");
    add("przewrot_okno",         &p.rollWindow,       "s od pierwszego uniku, w których drugi robi przewrót (0 = wyłączony)");
    add("wypad_dystans",         &p.lungeDistance,    "m (unik w przód + atak, tylko postacie z animacją wypadu)");
    add("wypad_okno",            &p.lungeWindow,      "s między unikiem w przód a atakiem, w dowolnej kolejności");
    add("wypad_obrazenia",       &p.lungeDamage,      "mnożnik obrażeń broni (1 = jak zwykły cios)");
    add("kopniecie_obrazenia",   &p.kickDamage,       "mnożnik obrażeń broni (0.1 = 10% zwykłego ciosu); koszt = koszt_ataku");
    add("kopniecie_odepchniecie",&p.kickPush,         "m");
    add("kopniecie_odepchniecie_slabe",&p.kickPushWeak,"m, gdy brakuje staminy (wtedy bez obrażeń)");
    add("zycie",                 &p.maxHp,            "ile trafień wytrzymuje");
    add("promien_trafienia",     &p.hitRadius,        "m, wielkość celu dla siekiery");
    add("stamina_max",           &p.maxStamina,       "");
    add("stamina_odnawianie",    &p.staminaRegen,     "na sekundę, w górnej 1/3 paska");
    add("stamina_tempo_dol",     &p.staminaRegenLow,  "mnożnik odnawiania w dolnej 1/3 paska");
    add("stamina_tempo_srodek",  &p.staminaRegenMid,  "mnożnik odnawiania w środkowej 1/3 paska");
    add("stamina_opoznienie",    &p.staminaRegenDelay,"s od ostatniego wysiłku do odnawiania");
    add("wycienczenie_czas",     &p.exhaustedDelay,   "s do odnawiania, gdy stamina spadła do zera");
    add("wycienczenie_obrazenia",&p.exhaustedDamage,  "mnożnik obrażeń ciosów w wycieńczeniu (0.2 = 1/5)");
    add("wycienczenie_tempo_ataku",&p.exhaustedSpeed, "mnożnik szybkości ciosów w wycieńczeniu (0.5 = 2x wolniej)");
    add("wycienczenie_skupienie",&p.exhaustedFocus,   "mnożnik skupienia odbieranego przeciwnikowi w wycieńczeniu");
    add("wycienczenie_unik",     &p.exhaustedDodge,   "mnożnik długości uniku w wycieńczeniu (0.5 = o połowę krótszy)");
    add("wycienczenie_nietykalnosc",&p.exhaustedDodgeSafe,"część uniku w wycieńczeniu, przez którą nic nie trafia (1 = cały)");
    add("koszt_ataku",           &p.attackCost,       "pierwszy cios");
    add("koszt_combo",           &p.comboCost,        "drugi cios combo");
    add("koszt_bloku_ciosu",     &p.blockHitCost,     "za każdy zablokowany cios");
    add("koszt_trzymania_bloku", &p.blockHoldDrain,   "na sekundę");
    add("koszt_uniku",           &p.dodgeCost,        "");
    add("koszt_przewrotu",       &p.rollCost,         "dolicza się do kosztu uniku");
    add("koszt_wypadu",          &p.lungeCost,        "dolicza się do kosztu uniku");
    add("ogluszenie_kopniecie",  &p.kickStun,         "s po kopnięciu");
    add("ogluszenie_trafienie",  &p.hitStun,          "s po zwykłym trafieniu (0 = brak)");
    add("ogluszenie_przelamanie",&p.guardBreakStun,   "s po przełamaniu bloku");
    add("gwiazdki_od",           &p.dazeFrom,         "s: ogłuszenie co najmniej tak długie widać (gwiazdki i kiwanie się)");
    add("gwiazdki_kiwanie",      &p.dazeSway,         "stopnie, o tyle kiwa się ogłuszona postać (0 = stoi prosto)");
    add("bufor_ataku",           &p.attackBufferTime, "s: atak wciśnięty w ogłuszeniu wykona się po nim");
    add("czas_podniesienia_bloku",&p.blockRaiseTime,  "s");
    add("atak_z_gory",           &p.overheadAttack,   "pionowy cios z góry zamiast ukośnego: 0 = nigdy, 1 = w ruchu do przodu, 2 = także stojąc");
    add("atak_z_galki",          &p.stickAttacks,     "1 = kierunek ciosu z wychylenia gałki / klawiszy przy każdym wciśnięciu, 0 = z ruchu postaci, combo w jedną stronę");
    add("obrona_pierwsza",       &p.defenseFirst,     "1 = blok i unik przerywają własny cios, odbicie i skok, 0 = czekają na ich koniec");
    add("skala_siekiery",        &p.axeScale,         "powiększenie siekiery względem modelu");
    add("parada_okno",           &p.parryWindow,      "s od wciśnięcia bloku, w których trafienie = parada");
    add("parada_ogluszenie",     &p.parryStun,        "s ogłuszenia atakującego po sparowaniu");
    add("parada_blokada",        &p.parryLockout,     "s po puszczeniu bloku, zanim kolejne wciśnięcie da paradę (anty-spam)");
}
} // namespace

void Settings::CopyCharacter(Player& from, Player& to)
{
    std::vector<std::pair<const char*, std::pair<float*, const char*>>> a, b;
    BindCharacter(a, from);
    BindCharacter(b, to);
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) *b[i].second.first = *a[i].second.first;
    to.baseMoveSpeed = from.baseMoveSpeed;
    to.baseAttackSpeed = from.baseAttackSpeed;
    to.grip = from.grip;
}

std::vector<Settings::Param> Settings::Bind(Player& player, Dummy& dummy, GameSettings& game)
{
    std::vector<Param> params;
    std::vector<std::pair<const char*, std::pair<float*, const char*>>> tmp;

    params.push_back({"tempo", "baseMoveSpeed", &game.baseMoveSpeed, "ruch wszystkich postaci, mnoży predkosc_* z sekcji [gracz] i [przeciwnik]"});
    params.push_back({"tempo", "baseAttackSpeed", &game.baseAttackSpeed, "ciosy wszystkich postaci (1 = normalne), razy szybkosc z bronie.ini"});
    params.push_back({"tempo", "playerMoveSpeedBuff", &player.moveSpeedBuff, "tylko gracz: 1 = bez zmian, 1.25 = o 25% szybciej"});
    params.push_back({"tempo", "playerAttackSpeedBuff", &player.attackSpeedBuff, "tylko gracz, też wypad i kopnięcie: 1 = bez zmian, 1.25 = o 25% szybciej"});
    params.push_back({"tempo", "playerOneHandAttackSpeedBuff", &player.oneHandAttackSpeedBuff, "tylko gracz, dodatkowo dla ciosów i wypadu białą bronią w jednej ręce: 1.15 = o 15% szybciej"});

    auto gun = [&](const char* k, float* v, const char* c) { params.push_back({"strzelanie", k, v, c}); };
    GunRules& r = player.gun;
    gun("celnosc_jednorecz_stoi",   &r.oneStand,   "%");
    gun("celnosc_jednorecz_idzie",  &r.oneWalk,    "%");
    gun("celnosc_jednorecz_biegnie",&r.oneRun,     "%");
    gun("celnosc_jednorecz_celuje", &r.oneAim,     "%, w miejscu i w ruchu");
    gun("celnosc_dwurecz_stoi",     &r.twoStand,   "%");
    gun("celnosc_dwurecz_idzie",    &r.twoWalk,    "%");
    gun("celnosc_dwurecz_biegnie",  &r.twoRun,     "%");
    gun("celnosc_dwurecz_celuje",   &r.twoAim,     "%, w miejscu");
    gun("celnosc_dwurecz_celuje_idzie",&r.twoAimWalk,"%");
    gun("ruch_jednorecz_chod",      &r.oneWalkSpeed,"mnożnik zwykłej prędkości chodu");
    gun("ruch_jednorecz_bieg",      &r.oneRunSpeed,"mnożnik zwykłej prędkości biegu");
    gun("ruch_jednorecz_celuje",    &r.oneAimSpeed,"mnożnik zwykłej prędkości chodu");
    gun("ruch_dwurecz_chod",        &r.twoWalkSpeed,"mnożnik chodu jednorącz (0.5 = o 50% wolniej)");
    gun("ruch_dwurecz_bieg",        &r.twoRunSpeed,"mnożnik biegu jednorącz (0.7 = o 30% wolniej)");
    gun("ruch_dwurecz_celuje",      &r.twoAimSpeed,"mnożnik celowania jednorącz (0.5 = o 50% wolniej)");
    gun("kat_bez_celowania",        &game.hipCone, "stopnie: tak daleko od kierunku patrzenia strzał sam znajdzie przeciwnika");
    gun("celowanie_przyciaganie",   &game.aimSnap, "stopnie: na początku celowania kamera obraca się do przeciwnika w tym kącie (0 = nigdy)");
    gun("celowanie_czulosc",        &game.aimSensitivity, "mnożnik szybkości kamery przy celowaniu");
    gun("kolo_broni_tempo",         &game.wheelSpeed, "tempo gry przy otwartym kole broni (1 = bez zwolnienia, 0 = stoi)");

    auto grip = [&](const char* k, float* v, const char* c) { params.push_back({"dwurecz", k, v, c}); };
    grip("obrazenia", &player.grip.damage,  "mnożnik obrazenia z bronie.ini");
    grip("szybkosc",  &player.grip.speed,   "mnożnik szybkosc (0.8 = o 20% wolniej)");
    grip("stamina",   &player.grip.stamina, "mnożnik kosztu ciosu i wypadu");
    grip("skupienie", &player.grip.focus,   "mnożnik skupienia odbieranego przeciwnikowi");

    BindCharacter(tmp, player);
    for (auto& t : tmp) params.push_back({"gracz", t.first, t.second.first, t.second.second});
    tmp.clear();
    BindCharacter(tmp, dummy.Body());
    for (auto& t : tmp) params.push_back({"przeciwnik", t.first, t.second.first, t.second.second});

    auto ai = [&](const char* k, float* v, const char* c) { params.push_back({"ai", k, v, c}); };
    ai("dystans_walki",          &dummy.engageDistance,     "m: poniżej przestaje podchodzić");
    ai("dystans_za_blisko",      &dummy.tooCloseDistance,   "m: poniżej cofa się");
    ai("dystans_biegu",          &dummy.runDistance,        "m: powyżej biegnie");
    ai("szansa_bloku",           &dummy.blockChanceMax,     "% przy pełnym skupieniu");
    ai("szansa_uniku",           &dummy.dodgeChanceMax,     "% przy pełnym skupieniu");
    ai("szansa_parady",          &dummy.parryChanceMax,     "% bloków, które są próbą parady (przy pełnym skupieniu, 0 = nigdy)");
    ai("szansa_combo",           &dummy.comboChance,        "%");
    ai("szansa_dwurecz",         &dummy.twoHandChance,      "% przeciwników, którzy na broń dwuręczną gracza chwytają swoją oburącz");
    ai("reakcja_dwurecz",        &dummy.gripReactionDelay,  "s, po których zmieniają chwyt");
    ai("rezerwa_staminy",        &dummy.staminaReserve,     "nie atakuje, jeśli zostałoby mniej staminy niż koszt ataku + rezerwa");
    ai("agresja",                &dummy.aggression,         "jak często atakują wszyscy przeciwnicy: 1 = normalnie, 1.5 = krótsze przerwy i szybszy odpoczynek o połowę");
    ai("przerwa_ataku_min",      &dummy.attackCooldownMin,  "s");
    ai("przerwa_ataku_max",      &dummy.attackCooldownMax,  "s");
    ai("odrodzenie",             &dummy.respawnDelay,       "s po śmierci");
    ai("reakcja_na_unik",        &dummy.dodgeReactionDelay, "s: po uniku gracza dopiero wtedy się obraca");
    ai("skupienie_max",          &dummy.maxFocus,           "");
    ai("skupienie_powtorzenie",  &dummy.focusLossRepeat,    "spadek, gdy gracz powtarza ten sam rodzaj ataku");
    ai("skupienie_zmiana",       &dummy.focusLossVariety,   "spadek za zmianę rodzaju: x1, x2, x3... kolejne zmiany");
    ai("skupienie_zmiana_max",   &dummy.focusLossVarietyMax,"największy spadek za jedną zmianę");
    ai("skupienie_obrona_gracza",&dummy.focusLossDefended,  "spadek, gdy gracz zablokuje / uniknie ciosu");
    ai("skupienie_parada_gracza",&dummy.focusLossParried,   "spadek, gdy gracz sparuje cios");
    ai("skupienie_odnawianie",   &dummy.focusRegen,         "na sekundę");
    ai("skupienie_opoznienie",   &dummy.focusRegenDelay,    "s spokoju przed odnawianiem");
    ai("przelamanie_max",        &dummy.maxBlockBreak,      "szansa (0..1) przełamania bloku przy skupieniu 0");

    auto ranged = [&](const char* k, float* v, const char* c) { params.push_back({"dystans", k, v, c}); };
    RangedRules& d = game.ranged;
    ranged("przerwa_min",           &d.pauseMin,     "s między atakami dystansowymi, wspólne dla wszystkich przeciwników");
    ranged("przerwa_max",           &d.pauseMax,     "s");
    ranged("szansa_drugiego",       &d.secondChance, "% szans, że zaraz po jednym zaatakuje następny (0 = zawsze jeden naraz)");
    ranged("szansa_doskoku",        &d.leapChance,   "% doskoków tam, gdzie można też rzucić butelką");
    ranged("cofanie_po",         &d.backOffAfter, "s: gdy wszyscy są za blisko, po tym czasie jeden odchodzi, żeby zaatakować z daleka (0 = nigdy)");
    ranged("butelka_zasieg_min",    &d.throwMin,     "m od gracza");
    ranged("butelka_zasieg_max",    &d.throwMax,     "m od gracza");
    ranged("butelka_zamach",        &d.throwWindup,  "s, zanim butelka wyleci z dłoni");
    ranged("butelka_predkosc",      &d.bottleSpeed,  "m/s");
    ranged("butelka_obrazenia",     &d.bottleDamage, "ile życia zabiera");
    ranged("butelka_koszt",         &d.throwCost,    "stamina przeciwnika");
    ranged("doskok_zasieg_min",     &d.leapMin,      "m od gracza");
    ranged("doskok_zasieg_max",     &d.leapMax,      "m od gracza");
    ranged("doskok_zamach",         &d.leapWindup,   "s przysiadu z bronią nad głową");
    ranged("doskok_lot",            &d.leapFlight,   "s lotu");
    ranged("doskok_obrazenia",      &d.leapDamage,   "mnożnik obrażeń broni");
    ranged("doskok_koszt",          &d.leapCost,     "stamina przeciwnika");
    ranged("doskok_przebija_blok",  &d.leapPierces,  "1 = blok i parada jedną ręką go nie zatrzymują, 0 = zatrzymują");

    auto press = [&](const char* k, float* v, const char* c) { params.push_back({"napieranie", k, v, c}); };
    PressRules& n = game.press;
    press("od",                   &n.from,       "s ciągłego atakowania z bliska, od których przeciwnik może odepchnąć");
    press("pewne_po",             &n.full,       "s, po których odpycha na pewno; szansa rośnie równo od 0 do 100% (0 = nigdy nie odpycha)");
    press("zasieg",               &n.range,      "m: ciosy z tej odległości to napieranie");
    press("przerwa",              &n.gap,        "s bez ciosu, po których gracz przestaje napierać");
    press("odepchniecie",         &n.push,       "m");
    press("zamach",               &n.windup,     "s, przez które da się uskoczyć przed odepchnięciem");
    press("szansa_doskoku",       &n.leapChance, "% szans na doskok zaraz po odepchnięciu");

    auto boss = [&](const char* k, float* v, const char* c) { params.push_back({"boss", k, v, c}); };
    BossRules& b = game.boss;
    boss("walki_na_portal",      &b.fightsPerPortal, "co tyle walk pojawia się portal na arenę bossa (0 = nigdy)");
    boss("ogluszenie_szansa",    &b.stunChance,      "% szans na ogłuszenie zwykłego przeciwnika (50 = dwa razy mniejsza)");
    boss("odnowa_po_smierci",    &b.freshAfterDeath, "1 = gdy gracz zginie, boss wraca do pełnego życia, 0 = zostaje ranny");
    boss("nastepny_zycie",       &b.nextHealth,      "% życia więcej przy każdym kolejnym bossie w tej samej grze");
    boss("nastepny_obrazenia",   &b.nextDamage,      "% obrażeń więcej, tak samo");
    boss("nastepny_agresja",     &b.nextAggression,  "% agresji więcej, tak samo, ale najwyżej [presja] poziom_max razy");
    boss("strzal_zycie",         &b.bulletHealth,    "% pełnego życia, które zabiera strzał z każdej broni; nie ogłusza (0 = jak zwykłemu przeciwnikowi)");
    boss("strzal_skupienie",     &b.bulletFocus,     "% pełnego skupienia, które zabiera sekunda celnego ognia z każdej broni; jeden strzał tyle razy przerwa z bronie.ini");
    boss("agresja",              &b.aggression,      "mnożnik [ai] agresja dla bossów");
    boss("przerwa_min",          &b.pauseMin,        "s zwykłej walki między atakami specjalnymi");
    boss("przerwa_max",          &b.pauseMax,        "s");
    boss("cegly_min",            &b.bricksMin,       "ile cegieł w serii");
    boss("cegly_max",            &b.bricksMax,       "");
    boss("cegly_odstep",         &b.brickEvery,      "s między rzutami");
    boss("cegly_predkosc",       &b.brickSpeed,      "m/s");
    boss("cegly_obrazenia",      &b.brickDamage,     "ile życia zabiera jedna");
    boss("cegly_wyprzedzenie",   &b.brickLead,       "0 = rzuca tam, gdzie gracz stoi, 1 = tam, gdzie dobiegnie");
    boss("cegly_od",             &b.brickFrom,       "m od gracza: stąd i dalej zwykle rzuca, bliżej zwykle bije serią");
    boss("seria_min",            &b.chopsMin,        "ile ciosów z góry");
    boss("seria_max",            &b.chopsMax,        "");
    boss("seria_tempo",          &b.chopSpeed,       "tempo pierwszego ciosu, razy szybkosc broni");
    boss("seria_przyspieszenie", &b.chopFaster,      "każdy następny cios tyle razy szybszy");
    boss("seria_obrazenia",      &b.chopDamage,      "mnożnik obrażeń broni");
    boss("seria_powtorki",       &b.chopRetries,     "tyle razy w serii ponawia cios, przed którym gracz uskoczył");
    boss("doskok_zamach",        &b.chopLeapWindup,  "s przysiadu przed doskokiem w serii");
    boss("doskok_lot",           &b.chopLeapFlight,  "s lotu");
    boss("doskok_zasieg",        &b.chopLeapMax,     "m");
    boss("baczek_min",           &b.spinMin,         "s kręcenia się");
    boss("baczek_max",           &b.spinMax,         "s");
    boss("baczek_zamach",        &b.spinWindup,      "s, zanim się rozkręci");
    boss("baczek_obrot",         &b.spinTurn,        "s na jeden obrót");
    boss("baczek_predkosc",      &b.spinSpeed,       "m/s, z jaką idzie na gracza");
    boss("baczek_obrazenia",     &b.spinDamage,      "mnożnik obrażeń broni, najwyżej jedno trafienie na obrót");
    boss("baczek_uniki",         &b.spinDodges,      "tyle uników gracza w bok uruchamia bączka...");
    boss("baczek_pamiec",        &b.spinMemory,      "...jeśli zdążył je zrobić w tylu sekundach");
    boss("glowny_po_walkach",    &b.mainAfter,       "po tylu walkach zaraz po mini bossie przychodzi główny boss (0 = nigdy)");
    boss("faza_przerwa",         &b.phaseTime,       "s między fazami głównego bossa: ładuje się i jest nietykalny");
    boss("torba_blokada",        &b.bagLock,         "s bez porażania po strzale w torbę");
    boss("pioruny_min",          &b.boltsMin,        "ile piorunów w serii");
    boss("pioruny_max",          &b.boltsMax,        "");
    boss("pioruny_odstep",       &b.boltEvery,       "s między pierwszymi dwoma");
    boss("pioruny_przyspieszenie",&b.boltFaster,     "każda następna przerwa tyle razy krótsza");
    boss("pioruny_ostrzezenie",  &b.boltWarn,        "s od zaznaczenia miejsca do uderzenia (skraca się razem z przerwami)");
    boss("pioruny_promien",      &b.boltRadius,      "m");
    boss("pioruny_obrazenia",    &b.boltDamage,      "ile życia zabiera jeden");
    boss("pioruny_wyprzedzenie", &b.boltLead,        "0 = uderza tam, gdzie gracz stoi, 1 = tam, gdzie dobiegnie");
    boss("pole_promien_od",      &b.fieldFrom,       "m, pole porażenia na początku");
    boss("pole_promien_do",      &b.fieldTo,         "m, i gdy przestanie rosnąć");
    boss("pole_rosnie",          &b.fieldGrow,       "s");
    boss("pole_czas",            &b.fieldLife,       "s do zniknięcia");
    boss("pole_obrazenia",       &b.fieldDamage,     "życia co pole_odstep; za każdym razem też szansa na porażenie");
    boss("pole_odstep",          &b.fieldTick,       "s");
    boss("ciecia_ile",           &b.slashes,         "ciosów bocznych po doskoku");
    boss("ciecia_tempo",         &b.slashSpeed,      "razy szybkosc broni");
    boss("ciecia_doskok",        &b.slashDash,       "m, najdłuższy doskok do gracza w każdym ciosie bocznym (0 = bije z miejsca)");
    boss("ciecia_obrazenia",     &b.slashDamage,     "mnożnik obrażeń broni, także ciosu z doskoku");
    boss("odepchniecie_pole",    &b.repelField,      "% szans, że piorun po odepchnięciu gracza zostawi pole");

    PressureRules& pr = game.pressure;
    auto pressure = [&](const char* k, float* v, const char* c) { params.push_back({"presja", k, v, c}); };
    pressure("poziom_max",       &pr.maxLevel,   "najwyższy poziom; każdy pokonany mini boss to jeden (0 = bez presji)");
    pressure("agresja",          &pr.aggression, "na poziom: o tyle rośnie mnożnik agresji (0.25 = na 4. poziomie dwa razy)");
    pressure("bieg_blizej",      &pr.runCloser,  "m na poziom: z tylu bliżej jeszcze biegnie do gracza, zamiast iść ([ai] dystans_biegu)");
    pressure("razem",            &pr.together,   "% na poziom: więcej szans, że zaraz po ataku z daleka zaatakuje drugi");
    pressure("okazja",           &pr.punish,     "% na poziom: szansa, że przeciwnik rzuci się na gracza, który się leczy, przeładowuje albo opadł z sił");
    pressure("okazja_czas",      &pr.punishTime, "s takiego zrywu");
    SupportRules& sr = game.support;
    auto sup = [&](const char* k, float* v, const char* c) { params.push_back({"przeszkadzajki", k, v, c}); };
    sup("po_pierwszym_bossie",   &sr.afterFirst,     "ilu w każdej walce po pierwszym mini bossie");
    sup("po_drugim_bossie",      &sr.afterSecond,    "po drugim: losowo od 1 do tylu, w dowolnej mieszance");
    sup("szansa",                &sr.chance,         "% walk, w których się pojawiają");
    auto medic = [&](const char* k, float* v, const char* c) { params.push_back({"sanitariusz", k, v, c}); };
    medic("agresja",             &sr.medicAggression,"mnożnik [ai] agresja: jak często leczy i bije");
    medic("zycie",               &sr.medicHealth,    "mnożnik życia zwykłego przeciwnika");
    medic("predkosc",            &sr.medicSpeed,     "mnożnik prędkości zwykłego przeciwnika");
    medic("leczenie_promien",    &sr.healRadius,     "m, zielony krąg na ziemi");
    medic("leczenie",            &sr.healAmount,     "część maks. życia, którą odzyskuje każdy w kręgu oprócz niego (0.12 = 12%)");
    medic("leczenie_co",         &sr.healEvery,      "s");
    medic("leczenie_zamach",     &sr.healWindup,     "s, przez które trafienie jeszcze przerywa leczenie");
    medic("ucieka_od",           &sr.medicFlee,      "m: gdy gracz jest bliżej, odchodzi");
    medic("walczy_od",           &sr.medicFight,     "m: gdy gracz go dopadnie, walczy");
    medic("walczy_czas",         &sr.medicFightTime, "s, potem znowu próbuje odejść");
    auto thrower = [&](const char* k, float* v, const char* c) { params.push_back({"rzucacz", k, v, c}); };
    thrower("agresja",           &sr.throwerAggression,"mnożnik [ai] agresja: krótsze przerwy przed serią i między butelkami");
    thrower("zycie",             &sr.throwerHealth,  "mnożnik życia zwykłego przeciwnika");
    thrower("predkosc",          &sr.throwerSpeed,   "mnożnik prędkości zwykłego przeciwnika; gracz bez ulepszeń ma 1.25 (playerMoveSpeedBuff)");
    thrower("butelki_min",       &sr.bottlesMin,     "ile butelek w serii");
    thrower("butelki_max",       &sr.bottlesMax,     "");
    thrower("butelki_odstep",    &sr.bottleEvery,    "s między butelkami");
    thrower("przerwa",           &sr.throwerPause,   "s od dobiegnięcia na miejsce do zamachu");
    thrower("butelka_predkosc",  &sr.bottleSpeed,    "m/s");
    thrower("butelka_obrazenia", &sr.bottleDamage,   "ile życia zabiera jedna");
    thrower("butelka_wyprzedzenie",&sr.bottleLead,   "0 = rzuca tam, gdzie gracz stoi, 1 = tam, gdzie dobiegnie");
    thrower("dystans_min",       &sr.throwerNear,    "m od gracza: stąd rzuca");
    thrower("dystans_max",       &sr.throwerFar,     "m od gracza");
    thrower("ucieka_od",         &sr.throwerFlee,    "m: gdy gracz jest bliżej, przerywa serię i ucieka");

    auto shock = [&](const char* k, float* v, const char* c) { params.push_back({"porazenie", k, v, c}); };
    shock("czas_min",            &game.shock.timeMin, "s, losowo od czas_min do czas_max");
    shock("czas_max",            &game.shock.timeMax, "s");
    shock("odpornosc",           &game.shock.rest,    "s po porażeniu, przez które nie da się porazić znowu");

    auto skill = [&](const char* k, float* v, const char* c) { params.push_back({"umiejetnosci", k, v, c}); };
    SkillRules& s = game.skills;
    skill("punkty_za_runde",      &s.pointsPerRound, "punkty umiejętności za pokonanie całej puli przeciwników");
    skill("segmenty",             &s.segments,       "ile razy powtarza się układ czterech ścieżek z węzłem (1-20)");
    skill("poziomy_sciezki",      &s.levels,         "punktów w ścieżce, które otwierają węzeł");
    skill("sila_ataku",           &s.damage,         "% obrażeń za punkt, ciosy i strzały");
    skill("szybkosc_ataku",       &s.attackSpeed,    "% za punkt, ciosy i szybkostrzelność");
    skill("stamina",              &s.stamina,        "za punkt");
    skill("zdrowie",              &s.health,         "za punkt, w punktach z ekranu (zycie = 10 to 100 punktów)");
    skill("wezel_koszt",          &s.hubCost,        "punkty umiejętności (0 = za darmo)");
    skill("wezel_sila_ataku",     &s.hubDamage,      "%");
    skill("wezel_szybkosc_ataku", &s.hubAttackSpeed, "%");
    skill("wezel_stamina",        &s.hubStamina,     "");
    skill("wezel_zdrowie",        &s.hubHealth,      "w punktach z ekranu");

    auto mod = [&](const char* k, float* v, const char* c) { params.push_back({"modyfikatory", k, v, c}); };
    const auto of = [&](Skill path, int which) { return &s.mods[(int)path][which]; };
    mod("ogluszenie_szansa",   of(Skill::Damage, 0),      "siła ataku 1: % szans, że trafienie białą bronią ogłuszy");
    mod("ogluszenie_czas",     &s.modStun,                "s, nie rośnie z poziomem");
    mod("koszt_dwureczna",     of(Skill::Damage, 1),      "siła ataku 2: o tyle % mniej staminy na ciosy bronią trzymaną oburącz");
    mod("ruch",                of(Skill::AttackSpeed, 0), "szybkość ataku 1: o tyle % szybsze poruszanie się");
    mod("koszt_jednoreczna",   of(Skill::AttackSpeed, 1), "szybkość ataku 2: o tyle % mniej staminy na ciosy bronią w jednej ręce");
    mod("stamina_odnawianie",  of(Skill::Stamina, 0),     "stamina 1: % szybciej");
    mod("wycienczenie",        of(Skill::Stamina, 1),     "stamina 2: 20 = wycieńczenie 1.2 raza krótsze");
    mod("apteczka_leczenie",   of(Skill::Health, 0),      "zdrowie 1: dodatkowe punkty życia z apteczki, w punktach z ekranu");
    mod("apteczka_szansa",     of(Skill::Health, 1),      "zdrowie 2: dodatkowe % szans na apteczkę z przeciwnika");

    auto g = [&](const char* k, float* v, const char* c) { params.push_back({"gra", k, v, c}); };
    g("odstep_postaci",   &game.personalSpace,      "m: minimalna odległość między postaciami");
    g("zasieg_locka",     &game.lockRange,          "m");
    g("odrodzenie_gracza",&game.playerRespawnDelay, "s po śmierci gracza");
    g("parada_zatrzymanie",&game.parryHitStop,      "s zatrzymania akcji po paradzie (efekt)");
    g("runda_zycie",      &game.roundHealTo,        "część maks. życia, do której wraca po rundzie; gdy ma więcej, nic się nie zmienia (1 = do pełna, 0 = nigdy)");
    g("runda_apteczki",   &game.roundMedkits,       "tyle apteczek dostaje po rundzie gracz, który nie ma żadnej (po mini bossie zawsze komplet i pełne życie)");
    g("apteczka_szansa",  &game.medkitChance,       "% szans, że pokonany przeciwnik upuści apteczkę");
    g("apteczka_leczenie",&game.medkitHeal,         "część maks. życia, którą oddaje apteczka (0.4 = 40%)");
    g("apteczka_znika",   &game.medkitLife,         "s, po których leżąca apteczka znika (0 = nigdy)");
    g("apteczka_max",     &game.medkitMax,          "tyle apteczek naraz może nosić gracz");
    g("apteczka_uzycie",  &player.healTime,         "s, tyle trwa zastrzyk; trafienie, obrona, atak i skok go przerywają");
    g("apteczka_tempo",   &player.healSpeedBuff,    "mnożnik szybkości zastrzyku (2 = dwa razy szybciej), pod przyszłe bonusy");
    g("apteczka_ruch",    &player.healMoveFactor,   "mnożnik prędkości chodu w trakcie zastrzyku");
    g("walki_na_dodatkowego",&game.fightsPerExtra,  "co tyle walk dochodzi dodatkowy przeciwnik (0 = zawsze jeden)");
    g("max_przeciwnikow", &game.maxEnemies,         "najwyżej tylu naraz (i nie więcej niż różnych wyglądów)");
    g("rejestr_walki",    &game.combatLog,          "1 = zapis walki do pliku w folderze logi obok gry (F2 = znacznik w zapisie), 0 = bez zapisu");
    g("krycie_przeszkod", &game.hiddenOpacity,      "krycie obiektu między kamerą a graczem: 0 = niewidoczny, 1 = bez przezroczystości");
    return params;
}

bool Settings::LoadAndApply(const std::string& path, Player& player, Dummy& dummy, GameSettings& game)
{
    std::ifstream f(path);
    lastPath_ = path;
    lastFound_ = (bool)f;
    lastApplied_ = 0;
    lastUnknown_ = false;
    if (!f) {
        TraceLog(LOG_WARNING, "SETTINGS: brak pliku %s", path.c_str());
        return false;
    }
    auto params = Bind(player, dummy, game);
    std::string line, section;
    int applied = 0, unknown = 0, lineNo = 0;
    while (std::getline(f, line)) {
        ++lineNo;
        const size_t hash = line.find_first_of("#;");
        if (hash != std::string::npos) line = line.substr(0, hash);
        line = Trim(line);
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') { section = Trim(line.substr(1, line.size() - 2)); continue; }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = Trim(line.substr(0, eq));
        std::string val = Trim(line.substr(eq + 1));
        for (char& c : val) if (c == ',') c = '.';  // pozwól na przecinek dziesiętny
        char* end = nullptr;
        const float v = std::strtof(val.c_str(), &end);
        if (end == val.c_str()) { TraceLog(LOG_WARNING, "SETTINGS: linia %d: zla wartosc '%s'", lineNo, val.c_str()); continue; }
        bool found = false;
        for (auto& p : params) {
            if (p.section == section && key == p.key) { *p.value = v; found = true; ++applied; break; }
        }
        if (!found) { ++unknown; TraceLog(LOG_WARNING, "SETTINGS: nieznany klucz [%s] %s", section.c_str(), key.c_str()); }
    }
    for (Player* p : {&player, &dummy.Body()}) {
        p->baseMoveSpeed = game.baseMoveSpeed;
        p->baseAttackSpeed = game.baseAttackSpeed;
        p->grip = player.grip;
    }
    lastApplied_ = applied;
    lastUnknown_ = unknown > 0;
    TraceLog(LOG_INFO, "SETTINGS: wczytano %d wartosci (nieznane: %d) z %s", applied, unknown, path.c_str());
    return true;
}

std::string Settings::LastMessage() const
{
    if (!lastFound_) return TextFormat(Tr().settingsMissingFmt, lastPath_.c_str());
    return TextFormat(Tr().settingsLoadedFmt, lastApplied_, lastUnknown_ ? Tr().settingsUnknown : "");
}

bool Settings::Write(const std::string& path, Player& player, Dummy& dummy, GameSettings& game)
{
    std::ofstream f(path);
    if (!f) return false;
    f << "# Ustawienia Onion Slasher - zmieniaj liczby i wciśnij F5 w grze, żeby je wczytać.\n"
         "# Brakujące wpisy zostają przy wartościach z kodu. Komentarz zaczyna się od # albo ;\n";
    const char* titles[][2] = {{"tempo", "Tempo gry: podstawa dla wszystkich i buffy gracza"},
                               {"strzelanie", "Broń palna gracza: celność i ruch"},
                               {"dwurecz", "Broń jednoręczna trzymana oburącz (Trójkąt / F), gracz i przeciwnicy"},
                               {"gracz", "Postać gracza"},
                               {"przeciwnik", "Postać przeciwnika (manekina) - te same parametry co gracz"},
                               {"ai", "Zachowanie przeciwnika i jego skupienie"},
                               {"dystans", "Ataki dystansowe przeciwników: rzut butelką i atak z doskoku"},
                               {"presja", "Presja: po każdym mini bossie przeciwnicy atakują częściej i śmielej. Życie i obrażenia bez zmian"},
                               {"przeszkadzajki", "Sanitariusz i Rzucacz butelek: kiedy przychodzą"},
                               {"sanitariusz", "Sanitariusz: leczy innych i unika gracza"},
                               {"rzucacz", "Rzucacz butelek: seria i zmiana pozycji"},
                               {"boss", "Portal na arenę i ataki bossa (kto jest bossem której mapy: bossowie.ini)"},
                               {"umiejetnosci", "Drzewko umiejętności gracza (po każdej rundzie)"},
                               {"modyfikatory", "Modyfikatory z węzłów drzewka, wartość za każdy poziom (1-5)"},
                               {"gra", "Ogólne"}};
    auto params = Bind(player, dummy, game);
    for (auto& t : titles) {
        f << "\n# " << t[1] << "\n[" << t[0] << "]\n";
        for (auto& p : params) {
            if (p.section != t[0]) continue;
            char num[32];
            std::snprintf(num, sizeof(num), "%g", *p.value);
            std::string line = std::string(p.key) + " = " + num;
            if (p.comment && *p.comment) {
                if (line.size() < 34) line.append(34 - line.size(), ' ');
                line += "# ";
                line += p.comment;
            }
            f << line << "\n";
        }
    }
    return true;
}
