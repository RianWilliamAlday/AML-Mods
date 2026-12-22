#include <mod/amlmod.h>

#include <aml-psdk/game_sa/entity/Vehicle.h>
#include <aml-psdk/game_sa/entity/Camera.h>
#include <aml-psdk/game_sa/engine/World.h>
#include <aml-psdk/game_sa/engine/Shadows.h>
#include <aml-psdk/game_sa/other/Clock.h>
#include <aml-psdk/game_sa/base/ColModel.h>
#include <aml-psdk/game_sa/engine/ModelInfo.h>
#include <aml-psdk/game_sa/engine/VehicleModelInfo.h>

MYMOD(net.Zmods64.taillightshadow, TailLightShadow, 1.4, Keinan)

// Tune these
static const float MAX_DIST     = 40.0f;
static const float POOL_LEN     = 1.4f;
static const float POOL_LEN_BRK = 2.2f;
static const float POOL_WIDTH   = 0.8f;
static const float Z_LIFT       = 0.12f;
static const bool  SINGLE_POOL  = false;
static const int   RED          = 70;
static const int   RED_BRAKE    = 140;
static const float DAY_BOOST    = 2.0f;
static const float SHADOW_RANGE = 7.0f; 
static uintptr_t g_texSym = 0;
static const int DUMMY_LIGHT_REAR_MAIN = 1;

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
    float width = POOL_WIDTH;
    if(SINGLE_POOL && count == 2) { count = 1; dummy.x = 0.0f; width = POOL_WIDTH * 2.4f; }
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
    if((TheCamera.GetPosition() - matrix.pos).Magnitude() > MAX_DIST) return;

    float along = veh->m_vecMoveSpeed.x * matrix.up.x + veh->m_vecMoveSpeed.y * matrix.up.y;
    bool reversing = veh->m_fGasPedal < 0.0f && along < -0.02f;
    bool braking = veh->m_fBreakPedal > 0.0f;
    bool bright = braking || reversing;
    bool lightsOn = (veh->m_nOverrideLights == 2) || (veh->m_nOverrideLights == 0 && veh->bLightsOn);
    if(!lightsOn) return;

    int red = bright ? RED_BRAKE : RED;
    if(CClock::GetIsTimeInRange(6, 20))
    {
        red = (int)(red * DAY_BOOST);
        if(red > 255) red = 255;
    }
    DrawPools(veh, matrix, tex, DUMMY_LIGHT_REAR_MAIN, 20,
              bright ? POOL_LEN_BRK : POOL_LEN, red, 0, 0);
}

ON_MOD_LOAD()
{
    void* game = aml->GetLibHandle("libGTASA.so");
    g_texSym = aml->GetSym(game, "gpShadowExplosionTex");
    HOOKSYM(DoVehicleLights, game, "_ZN8CVehicle15DoVehicleLightsER7CMatrixj");
}