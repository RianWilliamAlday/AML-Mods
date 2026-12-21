#include <mod/amlmod.h>

#include <aml-psdk/game_sa/entity/Entity.h>
#include <aml-psdk/game_sa/entity/Camera.h>
#include <aml-psdk/game_sa/engine/World.h>
#include <aml-psdk/game_sa/other/Coronas.h>

MYMOD(net.Zmods64.lightflare, LightFlare, 1.4, Zmods64)

static const float FADE_START = 5.0f;
static const float FADE_END   = 30.0f;
static const float FACING     = 0.85f;
static const float IN_VIEW    = 0.6f;
static const float MARGIN     = 0.15f;
static float FlareStrength(CEntity* e, u8 r, u8 g, const CVector& local)
{
    if(!e || !e->IsVehicle() || !e->GetMatrix()) return 0.0f;
    if(r > g * 2) return 0.0f;
    CVector offset = local;
    CVector light = e->GetMatrix()->TransformPos(offset);
    CVector camPos = TheCamera.GetPosition();
    CVector toCam = camPos - light;
    float dist = toCam.Magnitude();
    if(dist <= FADE_START) return 0.0f;

    CVector car = e->GetForward();
    if((car.x * toCam.x + car.y * toCam.y + car.z * toCam.z) / dist < FACING) return 0.0f;
    CVector cam = TheCamera.GetForward();
    if(-(cam.x * toCam.x + cam.y * toCam.y + cam.z * toCam.z) / dist < IN_VIEW) return 0.0f;

    const float pts[5][2] = { {0,0}, {MARGIN,0}, {-MARGIN,0}, {0,MARGIN}, {0,-MARGIN} };
    CEntity* oldIgnore = CWorld::pIgnoreEntity();
    CWorld::pIgnoreEntity() = e;
    bool clear = true;
    for(int i = 0; i < 5 && clear; ++i)
    {
        CVector p(local.x + pts[i][0], local.y, local.z + pts[i][1]);
        CVector target = e->GetMatrix()->TransformPos(p);
        clear = CWorld::GetIsLineOfSightClear(camPos, target, true, true, true, true, false, true, false);
    }
    CWorld::pIgnoreEntity() = oldIgnore;
    if(!clear) return 0.0f;

    float t = (dist - FADE_START) / (FADE_END - FADE_START);
    return t > 1.0f ? 1.0f : t;
}

DECL_HOOKv(RegType, uintptr_t id, CEntity* e, u8 r, u8 g, u8 b, u8 a, const CVector& pos,
    float size, float range, u8 type, eCoronaFlareType flare, u8 refl, u8 los, u8 trails,
    float angle, bool neon, float pull, bool fullBright, float fade, bool below, bool white)
{
    RegType(id, e, r, g, b, a, pos, size, range, type, flare, refl, los, trails,
        angle, neon, pull, fullBright, fade, below, white);

    float s = FlareStrength(e, r, g, pos);
    if(s <= 0.0f) return;

    RegType(id ^ 0x5A000000, e, (u8)(r * s), (u8)(g * s), (u8)(b * s), a, pos, 0.01f, range,
        type, FLARETYPE_SUN, 0, 1, 0, angle, false, pull, false, fade, false, false);
}

DECL_HOOKv(RegTex, uintptr_t id, CEntity* e, u8 r, u8 g, u8 b, u8 a, const CVector& pos,
    float size, float range, RwTexture* tex, eCoronaFlareType flare, u8 refl, u8 los, u8 trails,
    float angle, bool neon, float pull, bool fullBright, float fade, bool below, bool white)
{
    RegTex(id, e, r, g, b, a, pos, size, range, tex, flare, refl, los, trails,
        angle, neon, pull, fullBright, fade, below, white);

    float s = FlareStrength(e, r, g, pos);
    if(s <= 0.0f) return;

    RegTex(id ^ 0x5A000000, e, (u8)(r * s), (u8)(g * s), (u8)(b * s), a, pos, 0.01f, range,
        tex, FLARETYPE_SUN, 0, 1, 0, angle, false, pull, false, fade, false, false);
}

ON_MOD_LOAD()
{
    void* game = aml->GetLibHandle("libGTASA.so");
    HOOKSYM(RegType, game, "_ZN8CCoronas14RegisterCoronaEjP7CEntityhhhhRK7CVectorffhhhhhfbfbfbb");
    HOOKSYM(RegTex, game, "_ZN8CCoronas14RegisterCoronaEjP7CEntityhhhhRK7CVectorffP9RwTexturehhhhfbfbfbb");
}