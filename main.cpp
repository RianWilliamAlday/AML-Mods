#include <mod/amlmod.h>
#include <mod/config.h>

#include <aml-psdk/game_sa/Events.h>
#include <aml-psdk/game_sa/entity/PlayerPed.h>
#include <aml-psdk/game_sa/entity/Vehicle.h>
#include <aml-psdk/game_sa/engine/World.h>
#include <aml-psdk/game_sa/entity/Camera.h>
#include <aml-psdk/game_sa/other/Pools.h>
#include <aml-psdk/game_sa/engine/Shadows.h>
#include <aml-psdk/game_sa/other/Clock.h>
#include <aml-psdk/game_sa/base/ColModel.h>
#include <aml-psdk/game_sa/base/Timer.h>

MYMODCFG(net.Zmods64.underglow, Underglow, 1.4, Keinan)

// ---- Settings (loaded from the .ini) ----
static bool  ENABLED = true;
static int   COL_R = 0, COL_G = 160, COL_B = 255;   // static colour
static float BRIGHTNESS = 1.0f;                     // overall strength
static float DAY_BOOST = 2.0f;                      // extra strength in daytime (6:00-20:00)
static float LENGTH_SCALE = 1.3f, WIDTH_SCALE = 1.3f; // glow size compared with the car body
static float Z_LIFT = 0.12f;

static bool  BLINK = false;
static float BLINK_SPEED = 2.0f;                    // blinks per second
static bool  BLINK_SMOOTH = false;                  // true = fade in and out, false = hard on/off

static bool  CYCLE = false;
static float CYCLE_SECONDS = 6.0f;                  // seconds for one full trip through the colours

// Cars driven by other peds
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

static uintptr_t g_texSym = 0;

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
    if(!ok) return false; // trains and anything unknown never get it

    for(int i = 0; i < EXCLUDE_COUNT; ++i)
        if(EXCLUDE_MODELS[i] == veh->m_nModelIndex) return false;
    return true;
}

// Reads "411,541,451" into out[]; only real vehicle model IDs (400-611) are kept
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
    float r = COL_R / 255.0f, g = COL_G / 255.0f, b = COL_B / 255.0f;
    if(CYCLE && CYCLE_SECONDS > 0.01f) HueToRGB(t / CYCLE_SECONDS, r, g, b);

    // Blink
    float k = BRIGHTNESS;
    if(BLINK)
    {
        float phase = t * BLINK_SPEED;
        phase -= floorf(phase);
        if(BLINK_SMOOTH) k *= 0.5f - 0.5f * cosf(phase * 6.2831853f);
        else             k *= (phase < 0.5f) ? 1.0f : 0.0f;
    }
    if(CClock::GetIsTimeInRange(6, 20)) k *= DAY_BOOST;
    if(k <= 0.001f) return;

    // Size and centre from the vehicle's collision box
    float halfLen = 0.0f, halfWid = 0.0f;
    CVector localCenter(0.0f, 0.0f, 0.0f);
    GetBoxSize(veh, halfLen, halfWid, localCenter);
    halfLen *= LENGTH_SCALE;
    halfWid *= WIDTH_SCALE;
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

    CVector pos(c.x, c.y, z + Z_LIFT);
    float v = 255.0f * k;
    auto Ch = [&](float x) { float y = x * v; return (u8)(y < 0 ? 0 : (y > 255 ? 255 : y)); };
    CShadows::StoreCarLightShadow(veh, 40, tex, &pos,
        fwd.x * halfLen, fwd.y * halfLen,
        m->right.x * halfWid, m->right.y * halfWid,
        Ch(r), Ch(g), Ch(b), 7.0f);
}

ON_MOD_LOAD()
{
    const char* S = "Underglow";
    ENABLED       = cfg->Bind("Enabled", true, S)->GetBool();
    COL_R         = cfg->Bind("ColorR", 0, S)->GetInt();
    COL_G         = cfg->Bind("ColorG", 160, S)->GetInt();
    COL_B         = cfg->Bind("ColorB", 255, S)->GetInt();
    BRIGHTNESS    = cfg->Bind("Brightness", 1.0f, S)->GetFloat();
    DAY_BOOST     = cfg->Bind("DaytimeBoost", 2.0f, S)->GetFloat();
    LENGTH_SCALE  = cfg->Bind("LengthScale", 1.3f, S)->GetFloat();
    WIDTH_SCALE   = cfg->Bind("WidthScale", 1.3f, S)->GetFloat();
    Z_LIFT        = cfg->Bind("HeightLift", 0.12f, S)->GetFloat();

    BLINK         = cfg->Bind("Blink", false, S)->GetBool();
    BLINK_SPEED   = cfg->Bind("BlinkSpeed", 2.0f, S)->GetFloat();
    BLINK_SMOOTH  = cfg->Bind("BlinkSmooth", false, S)->GetBool();

    CYCLE         = cfg->Bind("ColorCycle", false, S)->GetBool();
    CYCLE_SECONDS = cfg->Bind("CycleSeconds", 6.0f, S)->GetFloat();
    cfg->Save();

    FOR_PLAYER  = cfg->Bind("ForPlayerVehicle", true, S)->GetBool();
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

    if(!ENABLED) return;

    void* game = aml->GetLibHandle("libGTASA.so");
    g_texSym = aml->GetSym(game, "gpShadowExplosionTex");

    Events::gameProcessEvent += []()
    {
        CVehicle* mine = FindPlayerVehicle(-1, false);
        if(mine && FOR_PLAYER) DrawGlow(mine);
        if(!FOR_PEDS) return;

        CVehiclePool* pool = CPools::ms_pVehiclePool;
        if(!pool) return;
        CVector cam = TheCamera.GetPosition();

        for(int i = 0; i < pool->GetSize(); ++i)
        {
            CVehicle* veh = pool->GetAt(i);
            if(!veh || veh == mine || !veh->m_pDriver || !veh->GetMatrix()) continue;

            // a model list limits it to specific cars
            if(PED_MODEL_COUNT > 0)
            {
                bool listed = false;
                for(int k = 0; k < PED_MODEL_COUNT && !listed; ++k) listed = (PED_MODELS[k] == veh->m_nModelIndex);
                if(!listed) continue;
            }
            // the chance picks a fixed share of cars, so a car does not flicker on and off
            if((int)(((uintptr_t)veh >> 4) % 100) >= PED_CHANCE) continue;
            if((cam - veh->GetPosition()).Magnitude() > PED_DIST) continue;

            DrawGlow(veh);
        }
    };
}