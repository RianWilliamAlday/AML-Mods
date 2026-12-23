#include <mod/amlmod.h>
#include <mod/config.h>
#include <time.h>
#include <stdlib.h>

#include <aml-psdk/game_sa/Events.h>
#include <aml-psdk/game_sa/entity/PlayerPed.h>
#include <aml-psdk/game_sa/other/Pools.h>
#include <aml-psdk/game_sa/base/Timer.h>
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

MYMODCFG(net.Zmods64.vehiclelights, VehicleLights, 1.6, Keinan)

static inline u8 Clamp8(float v) { return v < 0 ? 0 : (v > 255 ? 255 : (u8)v); }

static bool FLARE_ON = true;      // [Lensflare] Enabled
static bool TAILPOOL_ON = true;   // [TailLightPool] Enabled
static float TAIL_SIZE = 1.0f, TAIL_BRIGHT = 1.0f; // [TailLightPool] SizeScale, BrightnessScale
static int   TAIL_R = 255, TAIL_G = 0, TAIL_B = 0;  // [TailLightPool] ColorR/G/B

struct CoronaCfg { bool on; float size, bright; int r, g, b; }; // r,g,b = -1 keeps the game's colour
static CoronaCfg HEAD_C, TAIL_C, REV_C, BIKE_HEAD_C, BIKE_TAIL_C;

struct ShadowCfg { bool on; float len, width, bright; int r, g, b; };
static ShadowCfg CAR_SH, BIKE_SH;

//  1. Lens flare on vehicle headlights (fixed values)
static const float FADE_START = 5.0f;  // no flare at or below this distance (metres)
static const float FADE_END   = 25.0f; // full strength from this distance
static const float FLARE_MAX  = 40.0f; // flare appears at this distance (fades in over the last 10 m)
static const float FACING     = 0.85f; // how directly the car must point at the camera
static const float IN_VIEW    = 0.6f;  // how close to the screen centre it must be
static const float MARGIN     = 0.05f; // area around the headlight that must be visible

static float FlareStrength(CEntity* e, u8 r, u8 g, const CVector& local)
{
    if(!e || !e->IsVehicle() || !e->GetMatrix()) return 0.0f;
    if(r > g * 2) return 0.0f; // tail light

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

    // The centre and four points around it must all be unblocked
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
//  2. Corona editor + lens flare (one hook, since both use RegisterCorona)
DECL_HOOKv(RegTex, uintptr_t id, CEntity* e, u8 r, u8 g, u8 b, u8 a, const CVector& pos,
    float size, float range, RwTexture* tex, eCoronaFlareType flare, u8 refl, u8 los, u8 trails,
    float angle, bool neon, float pull, bool fullBright, float fade, bool below, bool white)
{
    u8 r0 = r, g0 = g; // original colour, used to tell the light types apart

    // Red = tail light, white at the front = headlight, white at the back = reverse light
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

    // a second, tiny corona that only carries the flare, dimmed by distance
    RegTex(id ^ 0x5A000000, e, (u8)(r * s), (u8)(g * s), (u8)(b * s), a, pos, 0.01f, range,
        tex, FLARETYPE_HEADLIGHTS, 0, 0, 0, angle, false, pull, false, fade, false, false);
}
//  3. Headlight pool editor (cars and bikes separately)
static uintptr_t g_expTexSym = 0;

// The game's own headlight pools (cars and bikes) go through here.
// The tail light pool below uses the explosion texture, so those calls are left alone.
DECL_HOOKv(StoreCarLightShadow, CVehicle* car, i32 id, RwTexture* tex, CVector* pos,
    float fx, float fy, float sx, float sy, u8 r, u8 g, u8 b, float radius)
{
    bool ours = g_expTexSym && tex == *(RwTexture**)g_expTexSym;
    const ShadowCfg& c = (car && car->IsBike()) ? BIKE_SH : CAR_SH;
    if(c.on && tex && !ours)
    {
        // Longer pool: move the centre forward so the near edge stays put instead of growing under the vehicle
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
//  4. Tail light ground pools (fixed values)
static const float POOL_MAX_DIST = 40.0f; // only draw for vehicles this close to the camera
static const float POOL_LEN      = 1.4f;  // length of the red pool behind the car
static const float POOL_LEN_BRK  = 2.2f;  // same while braking
static const float POOL_WIDTH    = 0.8f;
static const float Z_LIFT        = 0.12f; // raise the pool slightly so it can't sink under the surface
static const bool  SINGLE_POOL   = false; // true = one wide pool per car instead of two
static const int   RED           = 70;    // brightness, 0-255
static const int   RED_BRAKE     = 140;
static const float DAY_BOOST     = 2.0f;  // brightness multiplier in daytime (6:00-20:00)
static const float SHADOW_RANGE  = 7.0f;  // last parameter of StoreCarLightShadow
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

    // bikes and other single-light vehicles have the dummy on the centre line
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
                ok = fabsf(z - matrix.pos.z) < 2.0f; // sanity check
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

    bool braking = veh->m_fBreakPedal > 0.0f;
    // Parked, empty cars can hold the brake pedal down, so braking only counts with a driver
    bool bright = braking && veh->m_pDriver;

    // Draw when the vehicle's lights are on, or when the brake is lit
    bool lightsOn = (veh->m_nOverrideLights == 2) || (veh->m_nOverrideLights == 0 && veh->bLightsOn);
    // With the lights off, only braking lights it up
    bool brakeLit = braking && veh->m_pDriver;
    if(!lightsOn && !brakeLit) return;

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
//  5. Neon underglow (player and ped vehicles)
static bool  UG_ON = false;
static int   UG_R = 0, UG_G = 160, UG_B = 255;   // static colour
static float UG_BRIGHT = 1.0f;                     // overall strength
static float UG_DAY_BOOST = 2.0f;                      // extra strength in daytime (6:00-20:00)
static float UG_LEN = 1.3f, UG_WID = 1.3f; // glow size compared with the car body
static float UG_Z_LIFT = 0.12f;

static bool  BLINK = false;
static float BLINK_SPEED = 2.0f;                    // blinks per second
static bool  BLINK_SMOOTH = false;                  // true = fade in and out, false = hard on/off

static bool  CYCLE = false;
static float CYCLE_SECONDS = 6.0f;                  // seconds for one full trip through the colours

// Cars driven by other peds
static CVehicle* g_lastPlayerVeh = nullptr;
static CVehicle* g_prevMine = nullptr;   // the player's vehicle last frame
static bool  g_playerGlowOn = true;      // did the dice allow the glow for the current vehicle?
static int   UG_PLAYER_CHANCE = 100;        // [Underglow] PlayerChance: percent of your vehicles that get it
static bool  PLAYER_REROLL = false;      // [Underglow] RerollOnEnter: roll again every time you get in
static bool  FOR_PLAYER = true;       // [Underglow] ForPlayerVehicle
static bool  FOR_PEDS = false;        // [PedCars] Enabled
static int   PED_CHANCE = 100;        // [PedCars] Chance: percent of ped cars that get it
static float PED_DIST = 40.0f;        // [PedCars] MaxDistance
static int   PED_MODELS[64];          // [PedCars] ModelIDs (empty list = every model)
static int   PED_MODEL_COUNT = 0;

// Which kinds of vehicle get the glow ([VehicleTypes] in the .ini)
static bool TYPE_CARS = true, TYPE_BIKES = false, TYPE_QUADS = false, TYPE_BMX = false;
static bool TYPE_BOATS = false, TYPE_HELIS = false, TYPE_PLANES = false, TYPE_TRAILERS = false;
static int  EXCLUDE_MODELS[64];       // [VehicleTypes] ExcludeModelIDs: models that never get it
static int  EXCLUDE_COUNT = 0;


static bool VehicleAllowed(CVehicle* veh)
{
    bool ok = false;
    if(veh->IsAutomobile() || veh->IsMonsterTruck()) ok = TYPE_CARS;
    else if(veh->IsBike())        ok = TYPE_BIKES;
    else if(veh->IsQuad())        ok = TYPE_QUADS;
    else if(veh->IsBMX())         ok = TYPE_BMX;
    else if(veh->IsBoat())        ok = TYPE_BOATS;
    else if(veh->IsHeli() || veh->m_nVehicleClass == VEHICLE_FHELI)   ok = TYPE_HELIS;
    else if(veh->IsPlane() || veh->m_nVehicleClass == VEHICLE_FPLANE) ok = TYPE_PLANES;
    else if(veh->IsTrailer())     ok = TYPE_TRAILERS;
    if(!ok) return false;

    for(int i = 0; i < EXCLUDE_COUNT; ++i)
        if(EXCLUDE_MODELS[i] == veh->m_nModelIndex) return false;
    return true;
}

static void ParseModelList(const char* list, int* out, int& count, int maxCount)
{
    count = 0;
    while(list && *list && count < maxCount)
    {
        char* end = nullptr;
        long id = strtol(list, &end, 10);
        if(end == list) { ++list; continue; }
        if(id >= 400 && id <= 611) out[count++] = (int)id;
        list = end;
    }
}

// Hue (0-1) to RGB with full saturation and brightness
static void HueToRGB(float h, float& r, float& g, float& b)
{
    h -= floorf(h);
    float x = h * 6.0f;
    int i = (int)x;
    float f = x - i;
    switch(i % 6)
    {
        case 0: r = 1;     g = f;     b = 0;     break;
        case 1: r = 1 - f; g = 1;     b = 0;     break;
        case 2: r = 0;     g = 1;     b = f;     break;
        case 3: r = 0;     g = 1 - f; b = 1;     break;
        case 4: r = f;     g = 0;     b = 1;     break;
        default: r = 1;    g = 0;     b = 1 - f; break;
    }
}

static bool LightsAreOn(CVehicle* veh)
{
    return (veh->m_nOverrideLights == 2) || (veh->m_nOverrideLights == 0 && veh->bLightsOn);
}

// Vehicles that have had the glow, remembered so it stays when the player gets in or out
static CVehicle* g_remember[64];
static int g_rememberCount = 0;
static int g_rememberNext = 0;

static bool IsRemembered(CVehicle* veh)
{
    for(int i = 0; i < g_rememberCount; ++i) if(g_remember[i] == veh) return true;
    return false;
}

static void Remember(CVehicle* veh)
{
    if(IsRemembered(veh)) return;
    if(g_rememberCount < 64) g_remember[g_rememberCount++] = veh;
    else { g_remember[g_rememberNext] = veh; g_rememberNext = (g_rememberNext + 1) % 64; }
}

// Forget vehicles that are gone, so a new car in the same slot does not inherit the glow
static void ForgetMissing(CVehiclePool* pool)
{
    for(int i = 0; i < g_rememberCount; )
    {
        bool found = false;
        for(int k = 0; k < pool->GetSize() && !found; ++k) found = (pool->GetAt(k) == g_remember[i]);
        if(found) ++i;
        else g_remember[i] = g_remember[--g_rememberCount];
    }
}

// Half length, half width and local centre of the vehicle's collision box
static void GetBoxSize(CVehicle* veh, float& halfLen, float& halfWid, CVector& center)
{
    CColModel& col = veh->GetColModel();
    CVector mn = col.m_boundBox.m_vecMin;
    CVector mx = col.m_boundBox.m_vecMax;
    halfLen = (mx.y - mn.y) * 0.5f;
    halfWid = (mx.x - mn.x) * 0.5f;
    center.x = (mx.x + mn.x) * 0.5f;
    center.y = (mx.y + mn.y) * 0.5f;
    center.z = 0.0f;
}

static void DrawGlow(CVehicle* veh)
{
    if(!g_texSym || !VehicleAllowed(veh)) return;
    RwTexture* tex = *(RwTexture**)g_texSym;
    CMatrix* m = veh->GetMatrix();
    if(!tex || !m) return;

    float t = CTimer::m_snTimeInMilliseconds / 1000.0f;

    // Colour: static, or moving through the rainbow
    float r = UG_R / 255.0f, g = UG_G / 255.0f, b = UG_B / 255.0f;
    if(CYCLE && CYCLE_SECONDS > 0.01f) HueToRGB(t / CYCLE_SECONDS, r, g, b);

    // Blink
    float k = UG_BRIGHT;
    if(BLINK)
    {
        float phase = t * BLINK_SPEED;
        phase -= floorf(phase);
        if(BLINK_SMOOTH) k *= 0.5f - 0.5f * cosf(phase * 6.2831853f);
        else             k *= (phase < 0.5f) ? 1.0f : 0.0f;
    }
    if(CClock::GetIsTimeInRange(6, 20)) k *= UG_DAY_BOOST;
    if(k <= 0.001f) return;

    // Size and centre from the vehicle's collision box
    float halfLen = 0.0f, halfWid = 0.0f;
    CVector localCenter(0.0f, 0.0f, 0.0f);
    GetBoxSize(veh, halfLen, halfWid, localCenter);
    halfLen *= UG_LEN;
    halfWid *= UG_WID;
    CVector c = m->TransformPos(localCenter);

    CVector fwd(m->up.x, m->up.y, 0.0f);
    float fl = sqrtf(fwd.x * fwd.x + fwd.y * fwd.y);
    if(fl < 0.001f) return;
    fwd.x /= fl; fwd.y /= fl;

    // Ground height: the surface under the rear wheels, otherwise a ground search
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
            z = a.z - (nx * (c.x - a.x) + ny * (c.y - a.y)) / nz;
            ok = fabsf(z - m->pos.z) < 2.0f;
        }
    }
    if(!ok)
    {
        bool found = false;
        z = CWorld::FindGroundZFor3DCoord(c.x, c.y, m->pos.z + 1.0f, &found, nullptr);
        if(!found) z = m->pos.z - 0.6f;
    }

    CVector pos(c.x, c.y, z + UG_Z_LIFT);
    float v = 255.0f * k;
    auto Ch = [&](float x) { float y = x * v; return (u8)(y < 0 ? 0 : (y > 255 ? 255 : y)); };
    CShadows::StoreCarLightShadow(veh, 40, tex, &pos,
        fwd.x * halfLen, fwd.y * halfLen,
        m->right.x * halfWid, m->right.y * halfWid,
        Ch(r), Ch(g), Ch(b), 7.0f);
}

static void LoadCorona(CoronaCfg& c, const char* section)
{
    c.on     = cfg->Bind("Enabled", false, section)->GetBool();
    c.size   = cfg->Bind("SizeScale", 1.0f, section)->GetFloat();
    c.bright = cfg->Bind("BrightnessScale", 1.0f, section)->GetFloat();
    c.r      = cfg->Bind("ColorR", -1, section)->GetInt(); // -1 = game default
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

    const char* S = "Underglow";
    UG_ON       = cfg->Bind("Enabled", false, S)->GetBool();
    UG_R         = cfg->Bind("ColorR", 0, S)->GetInt();
    UG_G         = cfg->Bind("ColorG", 160, S)->GetInt();
    UG_B         = cfg->Bind("ColorB", 255, S)->GetInt();
    UG_BRIGHT    = cfg->Bind("Brightness", 1.0f, S)->GetFloat();
    UG_DAY_BOOST     = cfg->Bind("DaytimeBoost", 2.0f, S)->GetFloat();
    UG_LEN  = cfg->Bind("LengthScale", 1.3f, S)->GetFloat();
    UG_WID   = cfg->Bind("WidthScale", 1.3f, S)->GetFloat();
    UG_Z_LIFT        = cfg->Bind("HeightLift", 0.12f, S)->GetFloat();

    BLINK         = cfg->Bind("Blink", false, S)->GetBool();
    BLINK_SPEED   = cfg->Bind("BlinkSpeed", 2.0f, S)->GetFloat();
    BLINK_SMOOTH  = cfg->Bind("BlinkSmooth", false, S)->GetBool();

    CYCLE         = cfg->Bind("ColorCycle", false, S)->GetBool();
    CYCLE_SECONDS = cfg->Bind("CycleSeconds", 6.0f, S)->GetFloat();

    FOR_PLAYER  = cfg->Bind("ForPlayerVehicle", true, S)->GetBool();
    UG_PLAYER_CHANCE = cfg->Bind("PlayerChance", 100, S)->GetInt();
    PLAYER_REROLL = cfg->Bind("RerollOnEnter", false, S)->GetBool();
    FOR_PEDS    = cfg->Bind("Enabled", false, "PedCars")->GetBool();
    PED_CHANCE  = cfg->Bind("Chance", 100, "PedCars")->GetInt();
    PED_DIST    = cfg->Bind("MaxDistance", 40.0f, "PedCars")->GetFloat();
    ParseModelList(cfg->Bind("ModelIDs", "", "PedCars")->GetString(), PED_MODELS, PED_MODEL_COUNT, 64); // e.g. 411,541,451

    const char* V = "VehicleTypes";
    TYPE_CARS     = cfg->Bind("Cars", true, V)->GetBool();       // cars, trucks, monster trucks
    TYPE_BIKES    = cfg->Bind("Motorbikes", false, V)->GetBool();
    TYPE_QUADS    = cfg->Bind("Quads", false, V)->GetBool();
    TYPE_BMX      = cfg->Bind("Bicycles", false, V)->GetBool();
    TYPE_BOATS    = cfg->Bind("Boats", false, V)->GetBool();
    TYPE_HELIS    = cfg->Bind("Helicopters", false, V)->GetBool();
    TYPE_PLANES   = cfg->Bind("Planes", false, V)->GetBool();
    TYPE_TRAILERS = cfg->Bind("Trailers", false, V)->GetBool();
    ParseModelList(cfg->Bind("ExcludeModelIDs", "", V)->GetString(), EXCLUDE_MODELS, EXCLUDE_COUNT, 64);

    cfg->Save();

    void* game = aml->GetLibHandle("libGTASA.so");
    g_expTexSym = g_texSym = aml->GetSym(game, "gpShadowExplosionTex");

    // Only hook what is actually switched on
    if(FLARE_ON || HEAD_C.on || TAIL_C.on || REV_C.on || BIKE_HEAD_C.on || BIKE_TAIL_C.on)
        HOOKSYM(RegTex, game, "_ZN8CCoronas14RegisterCoronaEjP7CEntityhhhhRK7CVectorffP9RwTexturehhhhfbfbfbb");

    if(CAR_SH.on || BIKE_SH.on)
        HOOKSYM(StoreCarLightShadow, game, "_ZN8CShadows19StoreCarLightShadowEP8CVehicleiP9RwTextureP7CVectorffffhhhf");

    if(TAILPOOL_ON)
        HOOKSYM(DoVehicleLights, game, "_ZN8CVehicle15DoVehicleLightsER7CMatrixj");

    if(UG_ON)
    {
        srand((unsigned)time(nullptr));
        Events::gameProcessEvent += []()
        {
            CVehicle* mine = FindPlayerVehicle(-1, false);
            if(mine) g_lastPlayerVeh = mine;

            // Decide whether this vehicle gets the glow when the player gets into it
            CVehiclePool* pool = CPools::ms_pVehiclePool;
            if(!pool) return;
            ForgetMissing(pool);

            if(mine && mine != g_prevMine)
            {
                if(IsRemembered(mine))
                    g_playerGlowOn = true; // this car already had the glow (e.g. as a ped car), keep it
                else
                {
                    int roll = PLAYER_REROLL ? (rand() % 100) : (int)((((uintptr_t)mine >> 4) * 2654435761u >> 8) % 100);
                    g_playerGlowOn = roll < UG_PLAYER_CHANCE;
                }
            }
            if(mine && g_playerGlowOn && FOR_PLAYER) Remember(mine);
            g_prevMine = mine;
            CVector cam = TheCamera.GetPosition();

            // The vehicle the player left: keep it glowing while its lights are on
            CVehicle* left = nullptr;
            if(!mine && g_lastPlayerVeh)
            {
                for(int i = 0; i < pool->GetSize(); ++i)
                    if(pool->GetAt(i) == g_lastPlayerVeh) { left = g_lastPlayerVeh; break; } // still exists
                if(!left) g_lastPlayerVeh = nullptr;
            }

            if(FOR_PLAYER && g_playerGlowOn)
            {
                if(mine) DrawGlow(mine);
                else if(left && LightsAreOn(left) && (cam - left->GetPosition()).Magnitude() <= PED_DIST) DrawGlow(left);
            }

            if(!FOR_PEDS) return;

            for(int i = 0; i < pool->GetSize(); ++i)
            {
                CVehicle* veh = pool->GetAt(i);
                if(!veh || veh == mine || !veh->GetMatrix()) continue;
                if(FOR_PLAYER && veh == g_lastPlayerVeh) continue; // handled above

                // needs a driver, or (if enabled) its lights left on
                if(!veh->m_pDriver && !LightsAreOn(veh)) continue;

                bool remembered = IsRemembered(veh);
                if(!remembered)
                {
                    // a model list limits it to specific cars
                    if(PED_MODEL_COUNT > 0)
                    {
                        bool listed = false;
                        for(int k = 0; k < PED_MODEL_COUNT && !listed; ++k) listed = (PED_MODELS[k] == veh->m_nModelIndex);
                        if(!listed) continue;
                    }
                    // the chance picks a fixed share of cars, so a car does not flicker on and off
                    if((int)(((uintptr_t)veh >> 4) % 100) >= PED_CHANCE) continue;
                }
                if((cam - veh->GetPosition()).Magnitude() > PED_DIST) continue;

                DrawGlow(veh);
                Remember(veh);
            }
        };
    }
}