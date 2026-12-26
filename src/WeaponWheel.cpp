#include "WeaponWheel.hpp"

#include "Audio.hpp"
#include "ButtonIcons.hpp"
#include "GameInput.hpp"
#include "Lang.hpp"
#include "MenuUi.hpp"
#include "Player.hpp"
#include "Ui.hpp"

#include <raymath.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr int kIconSize = 256;
constexpr float kInner = 92.0f, kOuter = 290.0f;  // promienie koła
constexpr float kGap = 3.0f;                      // stopnie między połówkami koła
constexpr float kPick = 0.35f;                    // od takiego wychylenia w bok wskaźnik zmienia pozycję
constexpr float kMouseReach = 110.0f;             // piksele ruchu myszy na pełne wychylenie

RenderTexture2D RenderIcon(const Weapon& w, ToonShader& toon)
{
    RenderTexture2D icon = LoadRenderTexture(kIconSize, kIconSize);
    SetTextureFilter(icon.texture, TEXTURE_FILTER_BILINEAR);
    const BoundingBox bb = GetModelBoundingBox(w.model);
    const Vector3 mid = Vector3Scale(Vector3Add(bb.min, bb.max), 0.5f);
    const float size = std::fmax(std::hypot(bb.max.y - bb.min.y, bb.max.z - bb.min.z), 0.01f);
    Camera3D cam{};
    cam.position = Vector3Add(mid, {size * 3.0f, 0.0f, 0.0f});  // z boku, lufa w lewo
    cam.target = mid;
    cam.up = w.firearm ? Vector3{0.0f, 1.0f, 0.0f} : Vector3{0.0f, 1.0f, 1.0f};  // biała na ukos
    cam.fovy = size * 1.04f;
    cam.projection = CAMERA_ORTHOGRAPHIC;
    toon.SetView(cam.position);
    BeginTextureMode(icon);
    ClearBackground(BLANK);
    BeginMode3D(cam);
    DrawModel(w.model, {0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
    EndMode3D();
    EndTextureMode();
    return icon;
}
} // namespace

void WeaponWheel::Build(const WeaponList& weapons, ToonShader& toon)
{
    Unload();
    for (int i = 0; i < weapons.Count(); ++i) {
        const Weapon* w = weapons.Get(i);
        if (w->enemyOnly > 0.0f) continue;
        (w->firearm ? guns_ : melee_).items.push_back({w, RenderIcon(*w, toon)});
    }
}

void WeaponWheel::Unload()
{
    for (auto* side : {&guns_, &melee_}) {
        for (Item& it : side->items) UnloadRenderTexture(it.icon);
        side->items.clear();  // weapon zostaje: po F5 pozycja pamięta broń
    }
    open_ = false;
}

int WeaponWheel::Slot::Index() const
{
    for (int i = 0; i < (int)items.size(); ++i) if (items[i].weapon == weapon) return i;
    return 0;
}

const Weapon* WeaponWheel::Update(const InputState& in, const Weapon* current)
{
    if (!in.wheel) {
        const Slot& slot = left_ ? guns_ : melee_;
        const Weapon* picked = open_ && !slot.items.empty() ? slot.items[slot.Index()].weapon : nullptr;
        open_ = false;
        return picked;
    }
    if (!open_) {
        open_ = true;
        pointer_ = {0.0f, 0.0f};
        left_ = current && current->firearm;
        (left_ ? guns_ : melee_).weapon = current;  // broń w ręce mogła się zmienić poza kołem
    }
    if (in.aimStickActive) pointer_ = in.aimStick;
    else pointer_ = Vector2Add(pointer_, Vector2Scale(in.aimMouse, 1.0f / kMouseReach));
    if (Vector2Length(pointer_) > 1.0f) pointer_ = Vector2Normalize(pointer_);

    const bool left = std::fabs(pointer_.x) < kPick ? left_ : pointer_.x < 0.0f;
    if (left != left_ && !(left ? guns_ : melee_).items.empty()) {
        left_ = left;
        audio::Play("menu_wybor");
    }

    Slot& slot = left_ ? guns_ : melee_;
    const int count = (int)slot.items.size();
    if (in.wheelStep != 0 && count > 1) {
        slot.weapon = slot.items[(slot.Index() + in.wheelStep + count) % count].weapon;
        audio::Play("menu_wybor");
    }
    return nullptr;
}

void WeaponWheel::DrawSlot(bool left, const Player* player) const
{
    const Vector2 c = {(float)ui::Width() * 0.5f, (float)ui::Height() * 0.5f};
    const Slot& slot = left ? guns_ : melee_;
    const int count = (int)slot.items.size();
    const bool on = left == left_ && count > 0;
    const float start = (left ? 90.0f : -90.0f) + kGap, end = start + 180.0f - 2.0f * kGap;
    DrawRing(c, kInner, kOuter, start, end, 64, Fade(on ? menu::SELECTED : menu::BUTTON, count > 0 ? 0.92f : 0.5f));
    DrawRingLines(c, kInner, kOuter, start, end, 64, on ? menu::ACCENT : Fade(WHITE, 0.3f));

    const float side = left ? -1.0f : 1.0f;
    const float x = c.x + side * (kInner + kOuter) * 0.5f;
    const auto text = [x](const char* s, float y, int size, Color color) {
        DrawText(s, (int)x - MeasureText(s, size) / 2, (int)y, size, color);
    };
    if (count > 0) {
        const int i = slot.Index();
        const Weapon* w = slot.items[i].weapon;
        const Texture2D& tex = slot.items[i].icon.texture;
        const float size = 168.0f;
        DrawTexturePro(tex, {0.0f, 0.0f, (float)tex.width, -(float)tex.height}, {x, c.y - 24.0f, size, size},
                       {size * 0.5f, size * 0.5f}, 0.0f, on ? WHITE : Fade(WHITE, 0.6f));
        text(w->Name(), c.y + 66.0f, 20, on ? WHITE : LIGHTGRAY);
        if (player && w->firearm && w->magazine > 0.0f) {
            const Player::Ammo ammo = player->AmmoOf(w);
            text(TextFormat(Tr().ammoFmt, ammo.loaded, ammo.reserve), c.y + 92.0f, 18, ammo.loaded + ammo.reserve > 0 ? menu::ACCENT : RED);
        }
        text(TextFormat("%d / %d", i + 1, count), c.y - 134.0f, 16, on ? WHITE : LIGHTGRAY);
    }
    const char* title = left ? Tr().wheelGuns : Tr().wheelMelee;
    DrawText(title, (int)(c.x + side * 160.0f) - MeasureText(title, 22) / 2, (int)(c.y - kOuter - 34.0f), 22, menu::ACCENT);
}

void WeaponWheel::Draw(const Player* player) const
{
    if (!open_) return;
    DrawRectangle(0, 0, ui::Width(), ui::Height(), Fade(BLACK, 0.35f));
    DrawSlot(true, player);
    DrawSlot(false, player);
    const Vector2 c = {(float)ui::Width() * 0.5f, (float)ui::Height() * 0.5f};
    DrawCircleV(c, kInner - 6.0f, Fade(BLACK, 0.6f));
    icons::Draw(Tr().wheelHint, (int)c.x - icons::Measure(Tr().wheelHint, 18) / 2, (int)(c.y + kOuter + 40.0f), 18, RAYWHITE);
    const float r = kInner - 14.0f;
    DrawCircleV({c.x + pointer_.x * r, c.y - pointer_.y * r}, 5.0f, menu::ACCENT);
}
