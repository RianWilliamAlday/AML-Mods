#include <mod/amlmod.h>

#include <aml-psdk/game_sa/entity/Entity.h>
#include <aml-psdk/game_sa/other/Coronas.h>

MYMOD(net.Zmods64.lightflare, LightFlare, 1.0, Zmods64)

static const bool TAIL_LIGHTS = true;

static eCoronaFlareType Pick(CEntity* e, u8 r, u8 g, eCoronaFlareType old)
{
    return FLARETYPE_SUN;
    if(!e || !e->IsVehicle()) return old;
    if(!TAIL_LIGHTS && r > g * 2) return old;
    return FLARETYPE_HEADLIGHTS;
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