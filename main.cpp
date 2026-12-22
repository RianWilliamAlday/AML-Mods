#include <mod/amlmod.h>

#include <aml-psdk/game_sa/entity/Entity.h>
#include <aml-psdk/game_sa/entity/Vehicle.h>
#include <aml-psdk/game_sa/other/Coronas.h>
#include <aml-psdk/game_sa/engine/Shadows.h>

MYMOD(net.Zmods64.lighteditor, LightEditor, 1.0, Zmods64)

struct CoronaCfg { float size, bright; int r, g, b; }; // r,g,b = -1 keeps the game's colour
static CoronaCfg HEAD_C = {1,1,-1,-1,-1}, TAIL_C = {1,1,-1,-1,-1}, REV_C = {1,1,-1,-1,-1};

static bool  SH_ON = false;
static float SH_LEN = 1.0f, SH_WIDTH = 1.0f, SH_BRIGHT = 1.0f;
static int   SH_R = -1, SH_G = -1, SH_B = -1;
static uintptr_t g_headTexSym = 0;

static inline u8 Clamp8(float v) { return v < 0 ? 0 : (v > 255 ? 255 : (u8)v); }

// Corona editor: only vehicle lights.
// Red = tail light, white at the front = headlight, white at the back = reverse light
DECL_HOOKv(RegTex, uintptr_t id, CEntity* e, u8 r, u8 g, u8 b, u8 a, const CVector& pos,
    float size, float range, RwTexture* tex, eCoronaFlareType flare, u8 refl, u8 los, u8 trails,
    float angle, bool neon, float pull, bool fullBright, float fade, bool below, bool white)
{
    if(e && e->IsVehicle())
    {
        const CoronaCfg& c = (r > g * 2) ? TAIL_C : (pos.y > 0.0f ? HEAD_C : REV_C);
        if(c.r >= 0) r = (u8)c.r;
        if(c.g >= 0) g = (u8)c.g;
        if(c.b >= 0) b = (u8)c.b;
        size *= c.size;
        a = Clamp8(a * c.bright);
    }
    RegTex(id, e, r, g, b, a, pos, size, range, tex, flare, refl, los, trails,
        angle, neon, pull, fullBright, fade, below, white);
}

// Headlight ground shadow editor: the game's own headlight pools go through here
DECL_HOOKv(StoreCarLightShadow, CVehicle* car, i32 id, RwTexture* tex, CVector* pos,
    float fx, float fy, float sx, float sy, u8 r, u8 g, u8 b, float radius)
{
    if(SH_ON && g_headTexSym && tex && tex == *(RwTexture**)g_headTexSym)
    {
        fx *= SH_LEN; fy *= SH_LEN;
        sx *= SH_WIDTH; sy *= SH_WIDTH;
        r = Clamp8((SH_R >= 0 ? SH_R : r) * SH_BRIGHT);
        g = Clamp8((SH_G >= 0 ? SH_G : g) * SH_BRIGHT);
        b = Clamp8((SH_B >= 0 ? SH_B : b) * SH_BRIGHT);
    }
    StoreCarLightShadow(car, id, tex, pos, fx, fy, sx, sy, r, g, b, radius);
}

static void LoadCorona(CoronaCfg& c, const char* section)
{
    c.size   = cfg->Bind("SizeScale", 1.0f, section)->GetFloat();
    c.bright = cfg->Bind("BrightnessScale", 1.0f, section)->GetFloat();
    c.r      = cfg->Bind("ColorR", -1, section)->GetInt(); // -1 = game default
    c.g      = cfg->Bind("ColorG", -1, section)->GetInt();
    c.b      = cfg->Bind("ColorB", -1, section)->GetInt();
}

ON_MOD_LOAD()
{
    LoadCorona(HEAD_C, "HeadlightCorona");
    LoadCorona(TAIL_C, "TaillightCorona");
    LoadCorona(REV_C,  "ReverseCorona");

    const char* H = "HeadlightShadow";
    SH_ON     = cfg->Bind("Customize", false, H)->GetBool();
    SH_LEN    = cfg->Bind("LengthScale", 1.0f, H)->GetFloat();
    SH_WIDTH  = cfg->Bind("WidthScale", 1.0f, H)->GetFloat();
    SH_BRIGHT = cfg->Bind("BrightnessScale", 1.0f, H)->GetFloat();
    SH_R      = cfg->Bind("ColorR", -1, H)->GetInt();
    SH_G      = cfg->Bind("ColorG", -1, H)->GetInt();
    SH_B      = cfg->Bind("ColorB", -1, H)->GetInt();
    cfg->Save();

    void* game = aml->GetLibHandle("libGTASA.so");
    g_headTexSym = aml->GetSym(game, "gpShadowHeadLightsTex");
    HOOKSYM(RegTex, game, "_ZN8CCoronas14RegisterCoronaEjP7CEntityhhhhRK7CVectorffP9RwTexturehhhhfbfbfbb");
    HOOKSYM(StoreCarLightShadow, game, "_ZN8CShadows19StoreCarLightShadowEP8CVehicleiP9RwTextureP7CVectorffffhhhf");
}