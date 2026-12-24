#pragma once

// Zasady strzelania: celność i prędkość ruchu zależnie od chwytu i tego, co robi postać.
// Liczby są w assets/ustawienia.ini, sekcja [strzelanie].
struct GunRules {
    // celność w %: szansa, że strzał w stronę przeciwnika trafi
    float oneStand = 50.0f, oneWalk = 40.0f, oneRun = 25.0f, oneAim = 75.0f;
    float twoStand = 80.0f, twoWalk = 70.0f, twoRun = 40.0f, twoAim = 90.0f, twoAimWalk = 80.0f;

    // jednorącz: mnożniki zwykłej prędkości postaci
    float oneWalkSpeed = 1.0f, oneRunSpeed = 1.0f, oneAimSpeed = 0.5f;
    // dwurącz: mnożniki prędkości jednorącz w tej samej sytuacji
    float twoWalkSpeed = 0.5f, twoRunSpeed = 0.7f, twoAimSpeed = 0.5f;

    float Accuracy(bool twoHanded, bool aiming, bool moving, bool running) const
    {
        if (twoHanded) return aiming ? (moving ? twoAimWalk : twoAim) : running ? twoRun : moving ? twoWalk : twoStand;
        return aiming ? oneAim : running ? oneRun : moving ? oneWalk : oneStand;
    }
    float Speed(bool twoHanded, bool aiming, bool running) const
    {
        const float one = aiming ? oneAimSpeed : running ? oneRunSpeed : oneWalkSpeed;
        return twoHanded ? one * (aiming ? twoAimSpeed : running ? twoRunSpeed : twoWalkSpeed) : one;
    }
};
