#include <mod/amlmod.h>

#include <aml-psdk/game_sa/entity/Vehicle.h>
#include <aml-psdk/game_sa/entity/Camera.h>
#include <aml-psdk/game_sa/engine/World.h>
#include <aml-psdk/game_sa/engine/Shadows.h>
#include <aml-psdk/game_sa/engine/ModelInfo.h>
#include <aml-psdk/game_sa/engine/VehicleModelInfo.h>

MYMOD(net.Zmods64.taillightshadow, TailLightShadow, 1.0, Zmods64)

static const float MAX_DIST     = 60.0f;
static const float POOL_LEN     = 1.4f;
static const float POOL_LEN_BRK = 2.2f;
static const float POOL_WIDTH   = 0.8f;
static const int   RED          = 70;
static const int   RED_BRAKE    = 140;
static const int   WHITE        = 90;
static const float SHADOW_RANGE = 7.0f;

static uintptr_t g_texSym = 0;
static const int DUMMY_LIGHT_REAR_MAIN = 1;
static const int DUMMY_LIGHT_REAR_SECONDARY = 3;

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
    for(int i = 0; i < count; ++i)
    {
        CVector local = dummy;
        if(i == 1) local.x = -local.x;
        CVector light = matrix.TransformPos(local);

        float x = light.x + back.x * len * 0.5f;
        float y = light.y + back.y * len * 0.5f;
        bool found = false;
        float z = CWorld::FindGroundZFor3DCoord(x, y, light.z + 0.5f, &found, nullptr);
        if(!found) continue;

        CVector pos(x, y, z);
        CShadows::StoreCarLightShadow(veh, idBase + i, tex, &pos,
            back.x * len * 0.5f, back.y * len * 0.5f,
            matrix.right.x * POOL_WIDTH, matrix.right.y * POOL_WIDTH,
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

    if(veh->bLightsOn)
    {
        bool braking = veh->m_fBreakPedal > 0.0f;
        DrawPools(veh, matrix, tex, DUMMY_LIGHT_REAR_MAIN, 20,
                  braking ? POOL_LEN_BRK : POOL_LEN, braking ? RED_BRAKE : RED, 0, 0);
    }

    float along = veh->m_vecMoveSpeed.x * matrix.up.x + veh->m_vecMoveSpeed.y * matrix.up.y;
    if(veh->m_fGasPedal < 0.0f && along < -0.02f)
    {
        int d = DUMMY_LIGHT_REAR_SECONDARY;
        CBaseModelInfo* base = CModelInfo::ms_modelInfoPtrs[veh->m_nModelIndex];
        CVehicleModelInfo* mi = (CVehicleModelInfo*)base;
        if(mi && mi->m_pVehicleStruct)
        {
            CVector v = mi->m_pVehicleStruct->m_avDummyPos[d];
            if(v.x == 0.0f && v.y == 0.0f && v.z == 0.0f) d = DUMMY_LIGHT_REAR_MAIN;
        }
        DrawPools(veh, matrix, tex, d, 30, POOL_LEN, WHITE, WHITE, WHITE);
    }
}

ON_MOD_LOAD()
{
    void* game = aml->GetLibHandle("libGTASA.so");
    g_texSym = aml->GetSym(game, "gpShadowHeadLightsTex");
    HOOKSYM(DoVehicleLights, game, "_ZN8CVehicle15DoVehicleLightsER7CMatrixj");
}