#include "SkillMenu.hpp"

#include "Audio.hpp"
#include "ButtonIcons.hpp"
#include "Lang.hpp"
#include "MenuUi.hpp"
#include "Music.hpp"
#include "Platform.hpp"
#include "Ui.hpp"

#include <raylib.h>
#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

namespace {

using State = SkillTree::State;

constexpr Color COLORS[SKILL_COUNT] = {{230, 75, 65, 255}, {175, 120, 255, 255}, {240, 200, 40, 255}, {70, 205, 90, 255}};
constexpr float COLUMN_GAP = 198.0f, LEVEL_GAP = 68.0f;
constexpr float FAN = 96.0f;                         // od węzła do pierwszego poziomu i od ostatniego do węzła
constexpr float NODE_R = 25.0f, HUB_R = 46.0f, START_R = 20.0f;
constexpr float TREE_W = 850.0f, PANEL_W = 390.0f;
constexpr float MARGIN = 60.0f;                      // nad początkiem i pod końcem drzewka

float Left() { return ((float)ui::Width() - TREE_W - PANEL_W) * 0.5f; }
float SegmentHeight(const SkillTree& t) { return 2.0f * FAN + (float)(t.Levels() - 1) * LEVEL_GAP; }

// Położenie na ekranie; y drzewka liczy się od punktu startowego
Vector2 Place(const SkillTree& t, const SkillNode& n, float scroll)
{
    const float x = Left() + TREE_W * 0.5f, y = (float)n.segment * SegmentHeight(t) - scroll;
    if (n.IsHub()) return {x, y + SegmentHeight(t)};
    return {x + ((float)n.path - (SKILL_COUNT - 1) * 0.5f) * COLUMN_GAP, y + FAN + (float)n.level * LEVEL_GAP};
}

float Radius(const SkillNode& n) { return n.IsHub() ? HUB_R : NODE_R; }

float ClampScroll(const SkillTree& t, float scroll)
{
    const float last = (float)t.Segments() * SegmentHeight(t) + HUB_R + MARGIN - (float)ui::Height();
    return Clamp(scroll, -MARGIN, std::max(-MARGIN, last));
}

float ScrollTo(const SkillTree& t, const SkillNode& n) { return ClampScroll(t, Place(t, n, 0.0f).y - (float)ui::Height() * 0.5f); }

template <class F> void ForEachNode(const SkillTree& t, F f)
{
    for (int s = 0; s < t.Segments(); ++s) {
        for (int p = 0; p < SKILL_COUNT; ++p) for (int l = 0; l < t.Levels(); ++l) f(SkillNode{s, p, l});
        f(SkillNode{s, SkillNode::HUB, 0});
    }
}

bool Unlocked(State s) { return s == State::Available || s == State::NoPoints; }

// Zaznaczenie na początek: węzeł z niewybranym modyfikatorem, potem węzeł do kupienia, a jak go nie ma, następny punkt jak najniżej w drzewku
SkillNode FirstChoice(const SkillTree& t)
{
    SkillNode best, pending{-1, SkillNode::HUB, 0};
    ForEachNode(t, [&](const SkillNode& n) {
        if (n.IsHub() && t.PendingPath(n.segment) >= 0) pending = n;
        if (Unlocked(t.StateOf(n)) && (n.segment > best.segment || n.IsHub() || !Unlocked(t.StateOf(best)))) best = n;
    });
    return pending.segment >= 0 ? pending : best;
}

// column: ścieżka, do której wraca się z węzła
void Move(const SkillTree& t, SkillNode& n, int& column, const menu::Keys& k)
{
    if (!n.IsHub()) {
        if (k.left) n.path = (n.path + SKILL_COUNT - 1) % SKILL_COUNT;
        if (k.right) n.path = (n.path + 1) % SKILL_COUNT;
        column = n.path;
        if (k.up && n.level > 0) --n.level;
        else if (k.up && n.segment > 0) n = {n.segment - 1, SkillNode::HUB, 0};
        else if (k.down && n.level < t.Levels() - 1) ++n.level;
        else if (k.down) n = {n.segment, SkillNode::HUB, 0};
    } else if (k.up) {
        n = {n.segment, column, t.Levels() - 1};
    } else if (k.down && n.segment < t.Segments() - 1) {
        n = {n.segment + 1, column, 0};
    }
}

std::string BonusText(Skill skill, float value)
{
    const bool percent = skill == Skill::Damage || skill == Skill::AttackSpeed;
    return TextFormat("+%g%s", value, percent ? "%" : "");
}

// Modyfikatory liczone jako mnożnik (x1.2), reszta jako wartość dodawana albo odejmowana
bool IsFactor(Skill skill, int mod) { return skill == Skill::Stamina || (skill == Skill::AttackSpeed && mod == 0); }

std::string ModText(const SkillTree& t, const char* const (&formats)[SKILL_COUNT][MOD_COUNT], Skill skill, int mod, int tier)
{
    const float value = t.ModValue(skill, mod, tier);
    return TextFormat(formats[(int)skill][mod], IsFactor(skill, mod) ? 1.0f + value / 100.0f : value);
}

void DrawCenteredAt(const char* text, float x, float y, int size, Color c)
{
    DrawText(text, (int)(x - (float)MeasureText(text, size) * 0.5f), (int)(y - (float)size * 0.5f), size, c);
}

void DrawEdge(Vector2 a, Vector2 b, bool taken, Color c)
{
    DrawLineEx(a, b, taken ? 6.0f : 3.0f, taken ? c : Color{95, 105, 95, 255});
}

void DrawEdges(const SkillTree& t, float scroll)
{
    for (int s = 0; s < t.Segments(); ++s) {
        const Vector2 top = s == 0 ? Vector2{Left() + TREE_W * 0.5f, -scroll} : Place(t, {s - 1, SkillNode::HUB, 0}, scroll);
        const SkillNode hub{s, SkillNode::HUB, 0};
        for (int p = 0; p < SKILL_COUNT; ++p) {
            Vector2 from = top;
            for (int l = 0; l < t.Levels(); ++l) {
                const Vector2 to = Place(t, {s, p, l}, scroll);
                DrawEdge(from, to, t.StateOf({s, p, l}) == State::Taken, COLORS[p]);
                from = to;
            }
            DrawEdge(from, Place(t, hub, scroll), t.StateOf(hub) == State::Taken && t.StateOf({s, p, t.Levels() - 1}) == State::Taken, COLORS[p]);
        }
    }
}

void DrawNode(const SkillTree& t, const SkillNode& n, float scroll, bool selected)
{
    const Vector2 at = Place(t, n, scroll);
    const float r = Radius(n);
    if (at.y < -r - 10.0f || at.y > (float)ui::Height() + r + 10.0f) return;
    const State state = t.StateOf(n);
    const bool taken = state == State::Taken, open = Unlocked(state);
    const Color color = n.IsHub() ? menu::ACCENT : COLORS[n.path];
    const Color dark = {30, 38, 30, 255};

    const bool pending = n.IsHub() && t.PendingPath(n.segment) >= 0;
    if (state == State::Available || pending)  // pulsuje: można kupić albo wybrać modyfikator
        DrawCircleV(at, r + 7.0f + 2.5f * std::sin((float)GetTime() * 5.0f), Fade(color, 0.35f));
    DrawCircleV(at, r, taken || open ? color : Color{95, 105, 95, 255});
    DrawCircleV(at, r - (n.IsHub() ? 5.0f : 3.0f), taken && !n.IsHub() ? color : dark);
    if (n.IsHub() && taken) DrawCircleV(at, r - 5.0f, Color{105, 80, 15, 255});
    if (selected) DrawRing(at, r + 5.0f, r + 9.0f, 0.0f, 360.0f, 48, WHITE);

    if (n.IsHub()) {  // cztery bonusy w kolorach ścieżek, w tej samej kolejności
        for (int i = 0; i < SKILL_COUNT; ++i) {
            const std::string text = BonusText((Skill)i, t.NodeBonus(n, (Skill)i));
            DrawCenteredAt(text.c_str(), at.x + (i % 2 ? 19.0f : -18.0f), at.y + (i / 2 ? 11.0f : -10.0f), 16,
                           taken || open ? COLORS[i] : Fade(COLORS[i], 0.6f));
        }
        // wybrane modyfikatory: znaczki z numerem na dole węzła, w kolorach ścieżek
        for (int i = 0; i < SKILL_COUNT; ++i) {
            if (t.Choice(n.segment, i) < 0) continue;
            const float a = (90.0f - ((float)i - (SKILL_COUNT - 1) * 0.5f) * 32.0f) * DEG2RAD;
            const Vector2 pip = {at.x + std::cos(a) * r, at.y + std::sin(a) * r};
            DrawCircleV(pip, 11.0f, dark);
            DrawCircleV(pip, 9.0f, COLORS[i]);
            DrawCenteredAt(TextFormat("%d", t.Choice(n.segment, i) + 1), pip.x, pip.y + 1.0f, 14, dark);
        }
        return;
    }
    const std::string text = BonusText((Skill)n.path, t.NodeBonus(n, (Skill)n.path));
    DrawCenteredAt(text.c_str(), at.x, at.y + 1.0f, 18, taken ? dark : open ? WHITE : GRAY);
    if (n.level > 0) return;
    // nazwa ścieżki po zewnętrznej stronie, z dala od linii do węzła
    const char* name = Tr().skillNames[n.path];
    const int x = n.path < SKILL_COUNT / 2 ? (int)(at.x - r - 9.0f) - MeasureText(name, 16) : (int)(at.x + r + 9.0f);
    DrawText(name, x, (int)at.y + 2, 16, taken || open ? color : GRAY);
}

const char* Describe(const SkillTree& t, State state)
{
    const Strings& s = Tr();
    switch (state) {
        case State::Taken:         return s.skillTaken;
        case State::Available:     return s.skillAvailable;
        case State::NoPoints:      return s.skillNoPoints;
        case State::NeedsPrevious: return s.skillNeedsPrevious;
        case State::NeedsHub:      return s.skillNeedsHub;
        default:                   return TextFormat(s.skillNeedsPathFmt, t.Levels());
    }
}

Rectangle Panel() { return {Left() + TREE_W, 24.0f, PANEL_W - 14.0f, (float)ui::Height() - 48.0f}; }
Rectangle CloseButton()
{
    const Rectangle p = Panel();
    return {p.x + 20.0f, p.y + p.height - 66.0f, p.width - 40.0f, 46.0f};
}

void DrawPanel(const SkillTree& t, const SkillNode& selected)
{
    const Strings& s = Tr();
    const Rectangle p = Panel();
    DrawRectangleRec(p, Color{22, 30, 22, 235});
    DrawRectangleLinesEx(p, 2.0f, Fade(WHITE, 0.25f));
    const int x = (int)p.x + 20, right = (int)(p.x + p.width) - 20;
    int y = (int)p.y + 20;
    DrawText(s.skills, x, y, 32, menu::ACCENT);
    y += 42;
    DrawText(TextFormat(s.skillPointsFmt, t.Points()), x, y, 22, t.Points() > 0 ? WHITE : GRAY);
    y += 38;

    const auto row = [&](Skill skill, float bonus) {
        const std::string text = BonusText(skill, bonus);
        DrawText(s.skillNames[(int)skill], x, y, 20, LIGHTGRAY);
        DrawText(text.c_str(), right - MeasureText(text.c_str(), 20), y, 20, COLORS[(int)skill]);
        y += 28;
    };
    DrawText(s.skillTotal, x, y, 18, GRAY);
    y += 28;
    for (int i = 0; i < SKILL_COUNT; ++i) {
        row((Skill)i, t.Bonus((Skill)i));
        std::string mods;  // modyfikatory ścieżki w jednej linii
        for (int m = 0; m < MOD_COUNT; ++m) {
            const int tier = t.ModTier((Skill)i, m);
            if (tier > 0) mods += (mods.empty() ? "" : ", ") + ModText(t, s.modShortFmt, (Skill)i, m, tier);
        }
        if (mods.empty()) continue;
        DrawText(mods.c_str(), x + 12, y - 5, 16, COLORS[i]);
        y += 18;
    }
    y += 12;

    DrawText(selected.IsHub() ? s.skillHub : s.skillSelected, x, y, 18, GRAY);
    y += 28;
    for (int i = 0; i < SKILL_COUNT; ++i) if (selected.IsHub() || selected.path == i) row((Skill)i, t.NodeBonus(selected, (Skill)i));
    y += 6;
    const State state = t.StateOf(selected);
    if (selected.IsHub() && t.PendingPath(selected.segment) >= 0) icons::Draw(s.modAvailable, x, y, 16, menu::ACCENT);
    else if (selected.IsHub() && state == State::NoPoints) icons::Draw(s.modNoPoints, x, y, 16, ORANGE);
    else icons::Draw(Describe(t, state), x, y, 18, state == State::Available ? menu::ACCENT : state == State::Taken ? COLORS[(int)Skill::Health] : ORANGE);

    const Rectangle b = CloseButton();
    y = (int)b.y - 24 * SKILL_HINT_LINES - 8;
    for (const char* line : s.skillsHint) { icons::Draw(line, x, y, 16, GRAY); y += 24; }
    const bool hover = CheckCollisionPointRec(ui::Mouse(), b);
    DrawRectangleRec(b, hover ? menu::SELECTED : menu::BUTTON);
    DrawRectangleLinesEx(b, 2.0f, hover ? menu::ACCENT : Fade(WHITE, 0.25f));
    DrawCenteredAt(s.backToGame, b.x + b.width * 0.5f, b.y + b.height * 0.5f, 22, WHITE);
}

constexpr int ACCEPT = 0, UNDO = 1, ANSWERS = 2;
constexpr float ASK_W = 620.0f, ASK_H = 220.0f;

Rectangle AskBox() { return {((float)ui::Width() - ASK_W) * 0.5f, ((float)ui::Height() - ASK_H) * 0.5f, ASK_W, ASK_H}; }
Rectangle AnswerButton(int i)
{
    const Rectangle b = AskBox();
    const float width = (ASK_W - 60.0f) * 0.5f;
    return {b.x + 20.0f + (float)i * (width + 20.0f), b.y + 112.0f, width, 52.0f};
}

// Pytanie nad drzewkiem: zatwierdzić czy cofnąć
void DrawAsk(int answer)
{
    const Strings& s = Tr();
    const Rectangle b = AskBox();
    DrawRectangle(0, 0, ui::Width(), ui::Height(), Fade(BLACK, 0.55f));
    DrawRectangleRec(b, menu::BACKGROUND);
    DrawRectangleLinesEx(b, 3.0f, menu::ACCENT);
    menu::DrawCentered(s.skillsAsk, (int)b.y + 24, 30, menu::ACCENT);
    menu::DrawCentered(s.skillsAskInfo, (int)b.y + 70, 18, LIGHTGRAY);
    const char* labels[ANSWERS] = {s.skillsAccept, s.skillsUndo};
    for (int i = 0; i < ANSWERS; ++i) {
        const Rectangle r = AnswerButton(i);
        DrawRectangleRec(r, i == answer ? menu::SELECTED : menu::BUTTON);
        DrawRectangleLinesEx(r, i == answer ? 4.0f : 2.0f, i == answer ? menu::ACCENT : Fade(WHITE, 0.25f));
        DrawCenteredAt(labels[i], r.x + r.width * 0.5f, r.y + r.height * 0.5f, 24, WHITE);
    }
    menu::DrawCentered(s.skillsAskHint, (int)b.y + 184, 16, GRAY);
}

// Wybór modyfikatora nad drzewkiem: dwie karty jednej ścieżki. segment < 0 = okna nie ma
struct ModChoice {
    int segment = -1, path = 0, selected = 0;
    float wait = 0.0f;  // s bez reakcji: podwójne wciśnięcie przy kupowaniu niczego tu nie wybierze
    bool IsOpen() const { return segment >= 0; }
    // Pokazuje pierwszą ścieżkę segmentu, z której trzeba jeszcze wybrać, albo zamyka okno
    void Open(const SkillTree& t, int s)
    {
        path = t.PendingPath(s);
        segment = path >= 0 ? s : -1;
        selected = 0;
        wait = 0.3f;
    }
};

constexpr float MOD_W = 760.0f, MOD_H = 300.0f;

Rectangle ModBox() { return {((float)ui::Width() - MOD_W) * 0.5f, ((float)ui::Height() - MOD_H) * 0.5f, MOD_W, MOD_H}; }
Rectangle ModCard(int i)
{
    const Rectangle b = ModBox();
    const float width = (MOD_W - 60.0f) * 0.5f;
    return {b.x + 20.0f + (float)i * (width + 20.0f), b.y + 74.0f, width, 176.0f};
}

void DrawModChoice(const SkillTree& t, const ModChoice& choice)
{
    const Strings& s = Tr();
    const Rectangle b = ModBox();
    const Skill skill = (Skill)choice.path;
    const Color color = COLORS[choice.path];
    DrawRectangle(0, 0, ui::Width(), ui::Height(), Fade(BLACK, 0.55f));
    DrawRectangleRec(b, menu::BACKGROUND);
    DrawRectangleLinesEx(b, 3.0f, color);
    menu::DrawCentered(TextFormat(s.modTitleFmt, s.skillNames[choice.path]), (int)b.y + 24, 30, color);
    for (int i = 0; i < MOD_COUNT; ++i) {
        const Rectangle r = ModCard(i);
        const float x = r.x + r.width * 0.5f;
        const int tier = t.ModTier(skill, i);
        DrawRectangleRec(r, i == choice.selected ? menu::SELECTED : menu::BUTTON);
        DrawRectangleLinesEx(r, i == choice.selected ? 4.0f : 2.0f, i == choice.selected ? menu::ACCENT : Fade(WHITE, 0.25f));
        DrawCenteredAt(s.modNames[choice.path][i], x, r.y + 32.0f, 22, WHITE);
        DrawCenteredAt(ModText(t, s.modFmt, skill, i, std::min(tier + 1, MOD_TIERS)).c_str(), x, r.y + 82.0f, 34, color);
        DrawCenteredAt(TextFormat(s.modTierFmt, std::min(tier + 1, MOD_TIERS)), x, r.y + 122.0f, 20, LIGHTGRAY);
        if (tier > 0) DrawCenteredAt(TextFormat(s.modNowFmt, ModText(t, s.modFmt, skill, i, tier).c_str()), x, r.y + 150.0f, 18, GRAY);
    }
    menu::DrawCentered(s.modHint, (int)b.y + 266, 16, GRAY);
}

// answer < 0: bez pytania o zatwierdzenie
void Draw(const SkillTree& t, const SkillNode& selected, float scroll, const std::function<void()>& drawScene, int answer, const ModChoice& choice)
{
    BeginDrawing();
    ClearBackground(menu::BACKGROUND);
    if (drawScene) drawScene();
    ui::Begin();
    DrawRectangle(0, 0, ui::Width(), ui::Height(), Fade(BLACK, 0.72f));
    DrawEdges(t, scroll);
    const Vector2 start = {Left() + TREE_W * 0.5f, -scroll};
    DrawCircleV(start, START_R, menu::ACCENT);
    DrawCircleV(start, START_R - 5.0f, menu::BACKGROUND);
    DrawCircleV(start, START_R - 9.0f, menu::ACCENT);
    ForEachNode(t, [&](const SkillNode& n) { DrawNode(t, n, scroll, n == selected); });
    DrawPanel(t, selected);
    if (choice.IsOpen()) DrawModChoice(t, choice);
    if (answer >= 0) DrawAsk(answer);
    ui::End();
    EndDrawing();
}

} // namespace

bool RunSkillMenu(SkillTree& tree, const std::function<void()>& onAccept, const std::function<void()>& drawScene, float inputDelay)
{
    const SkillTree accepted = tree;  // do cofnięcia
    bool changed = false;             // wykupiono coś, co nie jest jeszcze zatwierdzone
    int answer = -1;                  // zaznaczona odpowiedź na pytanie, -1 = pytania nie ma
    ModChoice choice;
    SkillNode selected = FirstChoice(tree);
    int column = selected.IsHub() ? 0 : selected.path;
    float target = ScrollTo(tree, selected), scroll = target;
    platform::UnlockCursor();
    audio::Play("menu_ok");

    // Najpierw klatka, potem wejście: klawisz, który otworzył okno, już go nie zamknie
    for (bool stay = true; stay;) {
        if (!platform::NextFrame()) return false;
        const float dt = std::fmin(GetFrameTime(), 0.1f);
        music::Update(dt);
        Draw(tree, selected, scroll, drawScene, answer, choice);
        scroll += (target - scroll) * (1.0f - std::exp(-12.0f * dt));
        if (inputDelay > 0.0f) { inputDelay -= dt; continue; }

        if (answer >= 0) {
            const Rectangle buttons[ANSWERS] = {AnswerButton(ACCEPT), AnswerButton(UNDO)};
            if (menu::UpdateSelection(answer, buttons, ANSWERS)) {
                if (answer == ACCEPT) {
                    if (onAccept) onAccept();
                    break;
                }
                tree = accepted;
                changed = false;
                answer = -1;
                selected = FirstChoice(tree);
                column = selected.IsHub() ? 0 : selected.path;
                target = ScrollTo(tree, selected);
            } else if (menu::ReadKeys().back) {  // z powrotem do drzewka, wybór zostaje
                answer = -1;
                audio::Play("menu_wybor");
            }
            continue;
        }

        if (choice.IsOpen() && choice.wait > 0.0f) { choice.wait -= dt; continue; }
        if (choice.IsOpen()) {
            const Rectangle cards[MOD_COUNT] = {ModCard(0), ModCard(1)};
            if (menu::UpdateSelection(choice.selected, cards, MOD_COUNT)) {
                changed = tree.ChooseMod(choice.segment, choice.path, choice.selected) || changed;
                choice.Open(tree, choice.segment);  // następna pełna ścieżka tego węzła
            } else if (menu::ReadKeys().back) {     // wybór czeka w węźle
                choice = {};
                audio::Play("menu_wybor");
            }
            continue;
        }

        const menu::Keys keys = menu::ReadKeys();
        const SkillNode before = selected;
        Move(tree, selected, column, keys);
        if (!(selected == before)) target = ScrollTo(tree, selected);

        // Mysz: kółko przewija, najechanie zaznacza, kliknięcie kupuje
        target = ClampScroll(tree, target - GetMouseWheelMove() * 90.0f);
        const Vector2 mouse = ui::Mouse(), moved = GetMouseDelta();
        const bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        const bool overClose = CheckCollisionPointRec(mouse, CloseButton());
        bool take = keys.confirm;
        if (!CheckCollisionPointRec(mouse, Panel()) && (click || moved.x != 0.0f || moved.y != 0.0f)) {
            ForEachNode(tree, [&](const SkillNode& n) {
                if (!CheckCollisionPointCircle(mouse, Place(tree, n, scroll), Radius(n) + 4.0f)) return;
                selected = n;
                if (!n.IsHub()) column = n.path;
                take = take || click;
            });
        }

        bool sound = !(selected == before);
        if (take && tree.Take(selected)) {
            changed = true;
            choice.Open(tree, selected.segment);  // kupiony węzeł albo ścieżka zapełniona już po nim
            audio::Play("menu_ok");
            sound = false;
        } else if (take && selected.IsHub() && tree.PendingPath(selected.segment) >= 0) {
            choice.Open(tree, selected.segment);
            audio::Play("menu_ok");
            sound = false;
        } else if (keys.confirm && tree.Points() <= 0 && !(selected.IsHub() && tree.StateOf(selected) == State::NoPoints)) {
            stay = false;  // punkty wydane: ten sam przycisk wraca do gry, ale nie z węzła, na który brakuje punktu
        }
        if (keys.back || keys.start || IsKeyPressed(KEY_K) || (click && overClose)) stay = false;
        if (!stay && changed) {
            stay = true;
            answer = ACCEPT;
            audio::Play("menu_wybor");
        } else if (!stay) audio::Play("menu_ok");
        else if (sound) audio::Play("menu_wybor");
    }
    PollInputEvents();  // klawisz, który zamknął okno, nie działa już w grze
    return true;
}
