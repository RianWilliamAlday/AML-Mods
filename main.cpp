#include <mod/amlmod.h>

#include <aml-psdk/game_sa/entity/Entity.h>
#include <aml-psdk/game_sa/entity/Camera.h>
#include <aml-psdk/game_sa/other/Coronas.h>

MYMOD(net.Zmods64.lightflare, LightFlare, 1.3, Zmods64)

static const float MIN_DIST = 15.0f;
static const float FACING   = 0.85f;
static const float IN_VIEW  = 0.6f;

static eCoronaFlareType Pick(CEntity* e, u8 r, u8 g, eCoronaFlareType old)
{
    if(!e || !e->IsVehicle()) return old;
    if(r > g * 2) return old;

    CVector toCam = TheCamera.GetPosition() - e->GetPosition();
    float dist = toCam.Magnitude();
    if(dist < MIN_DIST) return old;

    CVector car = e->GetForward();
    if((car.x * toCam.x + car.y * toCam.y + car.z * toCam.z) / dist < FACING) return old;

    CVector cam = TheCamera.GetForward();
    if(-(cam.x * toCam.x + cam.y * toCam.y + cam.z * toCam.z) / dist < IN_VIEW) return old;

    return FLARETYPE_SUN;
}

DECL_HOOKv(RegType, uintptr_t id, CEntity* e, u8 r, u8 g, u8 b, u8 a, const CVector& pos,
    float size, float range, u8 type, eCoronaFlareType flare, u8 refl, u8 los, u8 trails,
    float angle, bool neon, float pull, bool fullBright, float fade, bool below, bool white)
{
    RegType(id, e, r, g, b, a, pos, size, range, type, Pick(e, r, g, flare), refl, los, trails,
        angle, neon, pull, fullBright, fade, below, white);
}

DECL_HOOKv(RegTex, uintptr_t id, CEntity* e, u8 r, u8 g, u8 b, u8 a, const CVector& pos,
    float size, float range, RwTexture* tex, eCoronaFlareType flare, u8 refl, u8 los, u8 trails,
    float angle, bool neon, float pull, bool fullBright, float fade, bool below, bool white)
{
    RegTex(id, e, r, g, b, a, pos, size, range, tex, Pick(e, r, g, flare), refl, los, trails,
        angle, neon, pull, fullBright, fade, below, white);
}

ON_MOD_LOAD()
{
    void* game = aml->GetLibHandle("libGTASA.so");
    HOOKSYM(RegType, game, "_ZN8CCoronas14RegisterCoronaEjP7CEntityhhhhRK7CVectorffhhhhhfbfbfbb");
    HOOKSYM(RegTex, game, "_ZN8CCoronas14RegisterCoronaEjP7CEntityhhhhRK7CVectorffP9RwTexturehhhhfbfbfbb");
}