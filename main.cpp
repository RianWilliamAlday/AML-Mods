#include <mod/amlmod.h>
#include <mod/config.h>

#include <aml-psdk/game_sa/entity/Entity.h>
#include <aml-psdk/game_sa/entity/Vehicle.h>
#include <aml-psdk/game_sa/other/Coronas.h>
#include <aml-psdk/game_sa/engine/Shadows.h>

MYMODCFG(net.Zmods64.lighteditor, LightEditor, 1.3, Keinan)

struct CoronaCfg { float size, bright; int r, g, b; };
static CoronaCfg HEAD_C = {1,1,-1,-1,-1}, TAIL_C = {1,1,-1,-1,-1}, REV_C = {1,1,-1,-1,-1};
static CoronaCfg BIKE_HEAD_C = {1,1,-1,-1,-1}, BIKE_TAIL_C = {1,1,-1,-1,-1};

struct ShadowCfg { bool on; float len, width, bright; int r, g, b; };
static ShadowCfg CAR_SH = {false,1,1,1,-1,-1,-1}, BIKE_SH = {false,1,1,1,-1,-1,-1};
static uintptr_t g_expTexSym = 0;

static inline u8 Clamp8(float v) { return v < 0 ? 0 : (v > 255 ? 255 : (u8)v); }

DECL_HOOKv(RegTex, uintptr_t id, CEntity* e, u8 r, u8 g, u8 b, u8 a, const CVector& pos,
    float size, float range, RwTexture* tex, eCoronaFlareType flare, u8 refl, u8 los, u8 trails,
    float angle, bool neon, float pull, bool fullBright, float fade, bool below, bool white)
{
    if(e && e->IsVehicle())
    {
        bool bike = ((CVehicle*)e)->IsBike();
        const CoronaCfg& c = bike ? ((r > g * 2) ? BIKE_TAIL_C : BIKE_HEAD_C)
                                  : ((r > g * 2) ? TAIL_C : (pos.y > 0.0f ? HEAD_C : REV_C));
        if(c.r >= 0) r = (u8)c.r;
        if(c.g >= 0) g = (u8)c.g;
        if(c.b >= 0) b = (u8)c.b;
        size *= c.size;
        a = Clamp8(a * c.bright);
    }
    RegTex(id, e, r, g, b, a, pos, size, range, tex, flare, refl, los, trails,
        angle, neon, pull, fullBright, fade, below, white);
}

DECL_HOOKv(StoreCarLightShadow, CVehicle* car, i32 id, RwTexture* tex, CVector* pos,
    float fx, float fy, float sx, float sy, u8 r, u8 g, u8 b, float radius)
{
    bool ours = g_expTexSym && tex == *(RwTexture**)g_expTexSym;
    const ShadowCfg& c = (car && car->IsBike()) ? BIKE_SH : CAR_SH;
    if(c.on && tex && !ours)
    {
        CVector moved = *pos;
        float flen = sqrtf(fx * fx + fy * fy);
        CVector fwd = car->GetForward();
        float flat = sqrtf(fwd.x * fwd.x + fwd.y * fwd.y);
        if(flat > 0.001f)
        {
            moved.x += fwd.x / flat * flen * (c.len - 1.0f);
            moved.y += fwd.y / flat * flen * (c.len - 1.0f);
        }
        fx *= c.len; fy *= c.len;
        sx *= c.width; sy *= c.width;
        r = Clamp8((c.r >= 0 ? c.r : r) * c.bright);
        g = Clamp8((c.g >= 0 ? c.g : g) * c.bright);
        b = Clamp8((c.b >= 0 ? c.b : b) * c.bright);
        StoreCarLightShadow(car, id, tex, &moved, fx, fy, sx, sy, r, g, b, radius);
        return;
    }
    StoreCarLightShadow(car, id, tex, pos, fx, fy, sx, sy, r, g, b, radius);
}

static void LoadCorona(CoronaCfg& c, const char* section)
{
    c.size   = cfg->Bind("SizeScale", 1.0f, section)->GetFloat();
    c.bright = cfg->Bind("BrightnessScale", 1.0f, section)->GetFloat();
    c.r      = cfg->Bind("ColorR", -1, section)->GetInt();
    c.g      = cfg->Bind("ColorG", -1, section)->GetInt();
    c.b      = cfg->Bind("ColorB", -1, section)->GetInt();
}

static void LoadShadow(ShadowCfg& c, const char* section)
{
    c.on     = cfg->Bind("Customize", false, section)->GetBool();
    c.len    = cfg->Bind("LengthScale", 1.0f, section)->GetFloat();
    c.width  = cfg->Bind("WidthScale", 1.0f, section)->GetFloat();
    c.bright = cfg->Bind("BrightnessScale", 1.0f, section)->GetFloat();
    c.r      = cfg->Bind("ColorR", -1, section)->GetInt();
    c.g      = cfg->Bind("ColorG", -1, section)->GetInt();
    c.b      = cfg->Bind("ColorB", -1, section)->GetInt();
}

ON_MOD_LOAD()
{
    LoadCorona(HEAD_C, "HeadlightCorona");
    LoadCorona(TAIL_C, "TaillightCorona");
    LoadCorona(REV_C,  "ReverseCorona");
    LoadCorona(BIKE_HEAD_C, "BikeHeadlightCorona");
    LoadCorona(BIKE_TAIL_C, "BikeTaillightCorona");

    LoadShadow(CAR_SH,  "HeadlightShadow");
    LoadShadow(BIKE_SH, "BikeHeadlightShadow");
    cfg->Save();

    void* game = aml->GetLibHandle("libGTASA.so");
    g_expTexSym = aml->GetSym(game, "gpShadowExplosionTex");
    HOOKSYM(RegTex, game, "_ZN8CCoronas14RegisterCoronaEjP7CEntityhhhhRK7CVectorffP9RwTexturehhhhfbfbfbb");
    HOOKSYM(StoreCarLightShadow, game, "_ZN8CShadows19StoreCarLightShadowEP8CVehicleiP9RwTextureP7CVectorffffhhhf");
}