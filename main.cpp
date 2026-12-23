#include <mod/amlmod.h>
#include <mod/config.h>

#include <aml-psdk/game_sa/entity/Entity.h>
#include <aml-psdk/game_sa/entity/Vehicle.h>
#include <aml-psdk/game_sa/entity/Camera.h>
#include <aml-psdk/game_sa/engine/World.h>
#include <aml-psdk/game_sa/engine/Shadows.h>
#include <aml-psdk/game_sa/other/Coronas.h>
#include <aml-psdk/game_sa/other/Clock.h>
#include <aml-psdk/game_sa/base/ColModel.h>
#include <aml-psdk/game_sa/engine/ModelInfo.h>
#include <aml-psdk/game_sa/engine/VehicleModelInfo.h>

MYMODCFG(net.Zmods64.vehiclelights, VehicleLights, 1.3, Keinan)

static inline u8 Clamp8(float v) { return v < 0 ? 0 : (v > 255 ? 255 : (u8)v); }

static bool FLARE_ON = true;
static bool TAILPOOL_ON = true;
static float TAIL_SIZE = 1.0f, TAIL_BRIGHT = 1.0f;
static int   TAIL_R = 255, TAIL_G = 0, TAIL_B = 0;

struct CoronaCfg { bool on; float size, bright; int r, g, b; };
static CoronaCfg HEAD_C, TAIL_C, REV_C, BIKE_HEAD_C, BIKE_TAIL_C;

struct ShadowCfg { bool on; float len, width, bright; int r, g, b; };
static ShadowCfg CAR_SH, BIKE_SH;

static const float FADE_START = 5.0f;
static const float FADE_END   = 25.0f;
static const float FLARE_MAX  = 40.0f;
static const float FACING     = 0.85f;
static const float IN_VIEW    = 0.6f;
static const float MARGIN     = 0.05f;

static float FlareStrength(CEntity* e, u8 r, u8 g, const CVector& local)
{
    if(!e || !e->IsVehicle() || !e->GetMatrix()) return 0.0f;
    if(r > g * 2) return 0.0f;

    CVector offset = local;
    CVector light = e->GetMatrix()->TransformPos(offset);
    CVector camPos = TheCamera.GetPosition();
    CVector toCam = camPos - light;
    float dist = toCam.Magnitude();
    if(dist <= FADE_START || dist >= FLARE_MAX) return 0.0f;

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
    if(t > 1.0f) t = 1.0f;
    float far = (FLARE_MAX - dist) / 10.0f;
    if(far < t) t = far;
    return t;
}

DECL_HOOKv(RegTex, uintptr_t id, CEntity* e, u8 r, u8 g, u8 b, u8 a, const CVector& pos,
    float size, float range, RwTexture* tex, eCoronaFlareType flare, u8 refl, u8 los, u8 trails,
    float angle, bool neon, float pull, bool fullBright, float fade, bool below, bool white)
{
    u8 r0 = r, g0 = g;
    
    if(e && e->IsVehicle())
    {
        bool bike = ((CVehicle*)e)->IsBike();
        bool red  = r0 > g0 * 2;
        const CoronaCfg& c = bike ? (red ? BIKE_TAIL_C : BIKE_HEAD_C)
                                  : (red ? TAIL_C : (pos.y > 0.0f ? HEAD_C : REV_C));
        if(c.on)
        {
            if(c.r >= 0) r = (u8)c.r;
            if(c.g >= 0) g = (u8)c.g;
            if(c.b >= 0) b = (u8)c.b;
            size *= c.size;
            a = Clamp8(a * c.bright);
        }
    }

    RegTex(id, e, r, g, b, a, pos, size, range, tex, flare, refl, los, trails,
        angle, neon, pull, fullBright, fade, below, white);

    if(!FLARE_ON) return;
    float s = FlareStrength(e, r0, g0, pos);
    if(s <= 0.0f) return;

    RegTex(id ^ 0x5A000000, e, (u8)(r * s), (u8)(g * s), (u8)(b * s), a, pos, 0.01f, range,
        tex, FLARETYPE_SUN, 0, 0, 0, angle, false, pull, false, fade, false, false);
}

static uintptr_t g_expTexSym = 0;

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

static const float POOL_MAX_DIST = 40.0f;
static const float POOL_LEN      = 1.4f;
static const float POOL_LEN_BRK  = 2.2f;
static const float POOL_WIDTH    = 0.8f;
static const float Z_LIFT        = 0.12f;
static const bool  SINGLE_POOL   = false;
static const int   RED           = 70;
static const int   RED_BRAKE     = 140;
static const float DAY_BOOST     = 2.0f;
static const float SHADOW_RANGE  = 7.0f;
static const int   DUMMY_LIGHT_REAR_MAIN = 1;

static uintptr_t g_texSym = 0;

static void DrawPools(CVehicle* veh, CMatrix& matrix, RwTexture* tex, int dummyIdx, int idBase,
                      float len, int r, int g, int b)
{
    CBaseModelInfo* base = CModelInfo::ms_modelInfoPtrs[veh->m_nModelIndex];
    if(!base) return;
    CVehicleModelInfo* mi = (CVehicleModelInfo*)base;
    if(!mi->m_pVehicleStruct) return;

    CVector dummy = mi->m_pVehicleStruct->m_avDummyPos[dummyIdx];
    if(dummy.x == 0.0f && dummy.y == 0.0f && dummy.z == 0.0f) return;

    CVector back(-matrix.up.x, -matrix.up.y, 0.0f);
    float blen = sqrtf(back.x * back.x + back.y * back.y);
    if(blen < 0.001f) return;
    back.x /= blen; back.y /= blen;

    int count = (fabsf(dummy.x) > 0.05f) ? 2 : 1;
    float width = POOL_WIDTH * TAIL_SIZE;
    len *= TAIL_SIZE;
    if(SINGLE_POOL && count == 2) { count = 1; dummy.x = 0.0f; width = POOL_WIDTH * TAIL_SIZE * 2.4f; }
    for(int i = 0; i < count; ++i)
    {
        CVector local = dummy;
        if(i == 1) local.x = -local.x;
        CVector light = matrix.TransformPos(local);

        float x = light.x + back.x * len * 0.5f;
        float y = light.y + back.y * len * 0.5f;
        float z = 0.0f;
        bool ok = false;
        const CStoredCollPoly& poly = veh->m_RearCollPoly;
        if(poly.m_bIsActual)
        {
            const CVector& a = poly.m_aMeshVertices[0];
            CVector u = poly.m_aMeshVertices[1] - a;
            CVector w = poly.m_aMeshVertices[2] - a;
            float nx = u.y * w.z - u.z * w.y;
            float ny = u.z * w.x - u.x * w.z;
            float nz = u.x * w.y - u.y * w.x;
            if(fabsf(nz) > 0.01f)
            {
                z = a.z - (nx * (x - a.x) + ny * (y - a.y)) / nz;
                ok = fabsf(z - matrix.pos.z) < 2.0f;
            }
        }
        if(!ok)
        {
            bool found = false;
            z = CWorld::FindGroundZFor3DCoord(x, y, light.z + 2.0f, &found, nullptr);
            if(!found) z = matrix.pos.z - 0.6f;
        }

        CVector pos(x, y, z + Z_LIFT);
        CShadows::StoreCarLightShadow(veh, idBase + i, tex, &pos,
            back.x * len * 0.5f, back.y * len * 0.5f,
            matrix.right.x * width, matrix.right.y * width,
            (u8)r, (u8)g, (u8)b, SHADOW_RANGE);
    }
}

DECL_HOOKv(DoVehicleLights, CVehicle* veh, CMatrix& matrix, u32 flags)
{
    DoVehicleLights(veh, matrix, flags);

    if(!g_texSym) return;
    RwTexture* tex = *(RwTexture**)g_texSym;
    if(!tex) return;
    if((TheCamera.GetPosition() - matrix.pos).Magnitude() > POOL_MAX_DIST) return;

    float along = veh->m_vecMoveSpeed.x * matrix.up.x + veh->m_vecMoveSpeed.y * matrix.up.y;
    bool reversing = veh->m_fGasPedal < 0.0f && along < -0.02f;
    bool braking = veh->m_fBreakPedal > 0.0f;
    bool bright = (braking || reversing) && veh->m_pDriver;
    bool lightsOn = (veh->m_nOverrideLights == 2) || (veh->m_nOverrideLights == 0 && veh->bLightsOn);
    if(!lightsOn && !bright) return;

    int red = bright ? RED_BRAKE : RED;
    if(CClock::GetIsTimeInRange(6, 20))
    {
        red = (int)(red * DAY_BOOST);
    }
    red = (int)(red * TAIL_BRIGHT);
    if(red > 255) red = 255;
    DrawPools(veh, matrix, tex, DUMMY_LIGHT_REAR_MAIN, 20,
              bright ? POOL_LEN_BRK : POOL_LEN,
              red * TAIL_R / 255, red * TAIL_G / 255, red * TAIL_B / 255);
}

static void LoadCorona(CoronaCfg& c, const char* section)
{
    c.on     = cfg->Bind("Enabled", false, section)->GetBool();
    c.size   = cfg->Bind("SizeScale", 1.0f, section)->GetFloat();
    c.bright = cfg->Bind("BrightnessScale", 1.0f, section)->GetFloat();
    c.r      = cfg->Bind("ColorR", -1, section)->GetInt();
    c.g      = cfg->Bind("ColorG", -1, section)->GetInt();
    c.b      = cfg->Bind("ColorB", -1, section)->GetInt();
}

static void LoadShadow(ShadowCfg& c, const char* section)
{
    c.on     = cfg->Bind("Enabled", false, section)->GetBool();
    c.len    = cfg->Bind("LengthScale", 1.0f, section)->GetFloat();
    c.width  = cfg->Bind("WidthScale", 1.0f, section)->GetFloat();
    c.bright = cfg->Bind("BrightnessScale", 1.0f, section)->GetFloat();
    c.r      = cfg->Bind("ColorR", -1, section)->GetInt();
    c.g      = cfg->Bind("ColorG", -1, section)->GetInt();
    c.b      = cfg->Bind("ColorB", -1, section)->GetInt();
}

ON_MOD_LOAD()
{
    FLARE_ON    = cfg->Bind("Enabled", true, "Lensflare")->GetBool();
    TAILPOOL_ON = cfg->Bind("Enabled", true, "TailLightPool")->GetBool();
    TAIL_SIZE   = cfg->Bind("SizeScale", 1.0f, "TailLightPool")->GetFloat();
    TAIL_BRIGHT = cfg->Bind("BrightnessScale", 1.0f, "TailLightPool")->GetFloat();
    TAIL_R      = cfg->Bind("ColorR", 255, "TailLightPool")->GetInt();
    TAIL_G      = cfg->Bind("ColorG", 0, "TailLightPool")->GetInt();
    TAIL_B      = cfg->Bind("ColorB", 0, "TailLightPool")->GetInt();

    LoadCorona(HEAD_C,      "HeadlightCorona");
    LoadCorona(TAIL_C,      "TaillightCorona");
    LoadCorona(REV_C,       "ReverseCorona");
    LoadCorona(BIKE_HEAD_C, "BikeHeadlightCorona");
    LoadCorona(BIKE_TAIL_C, "BikeTaillightCorona");

    LoadShadow(CAR_SH,  "HeadlightShadow");
    LoadShadow(BIKE_SH, "BikeHeadlightShadow");
    cfg->Save();

    void* game = aml->GetLibHandle("libGTASA.so");
    g_expTexSym = g_texSym = aml->GetSym(game, "gpShadowExplosionTex");

    if(FLARE_ON || HEAD_C.on || TAIL_C.on || REV_C.on || BIKE_HEAD_C.on || BIKE_TAIL_C.on)
        HOOKSYM(RegTex, game, "_ZN8CCoronas14RegisterCoronaEjP7CEntityhhhhRK7CVectorffP9RwTexturehhhhfbfbfbb");

    if(CAR_SH.on || BIKE_SH.on)
        HOOKSYM(StoreCarLightShadow, game, "_ZN8CShadows19StoreCarLightShadowEP8CVehicleiP9RwTextureP7CVectorffffhhhf");

    if(TAILPOOL_ON)
        HOOKSYM(DoVehicleLights, game, "_ZN8CVehicle15DoVehicleLightsER7CMatrixj");
}