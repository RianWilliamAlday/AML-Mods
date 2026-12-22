#include <mod/amlmod.h>

#include <aml-psdk/game_sa/Events.h>
#include <aml-psdk/game_sa/entity/PlayerPed.h>
#include <aml-psdk/game_sa/entity/Vehicle.h>
#include <aml-psdk/game_sa/entity/Camera.h>
#include <aml-psdk/game_sa/other/Pools.h>

MYMOD(net.Zmods64.bikelightfix, BikeLightFix, 1.0, Keinan)

static const float MAX_DIST = 40.0f;

ON_MOD_LOAD()
{
    Events::gameProcessEvent += []()
    {
        CVehiclePool* pool = CPools::ms_pVehiclePool;
        if(!pool) return;

        CVehicle* mine = FindPlayerVehicle(-1, false);
        CVector cam = TheCamera.GetPosition();

        for(int i = 0; i < pool->GetSize(); ++i)
        {
            CVehicle* veh = pool->GetAt(i);
            if(!veh || veh == mine || !veh->IsBike() || !veh->GetMatrix()) continue;

            bool lightsOn = (veh->m_nOverrideLights == 2) || (veh->m_nOverrideLights == 0 && veh->bLightsOn);
            if(!lightsOn) continue;
            if((cam - veh->GetPosition()).Magnitude() > MAX_DIST) continue;

            veh->DoHeadLightReflectionSingle(*veh->GetMatrix(), 0);
        }
    };
}