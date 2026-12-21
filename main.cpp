#include <mod/amlmod.h>

#include <aml-psdk/game_sa/Events.h>
#include <aml-psdk/game_sa/entity/PlayerPed.h>
#include <aml-psdk/game_sa/entity/Vehicle.h>
#include <aml-psdk/game_sa/engine/Pad.h>
#include <aml-psdk/game_sa/other/Pools.h>
#include <aml-psdk/game_sa/other/Cheat.h>
#include <aml-psdk/game_sa/enum/Cheats.h>

MYMOD(net.Zmods64.vehiclepunch, VehiclePunch, 1.0, Zmods64)

static const float REACH = 4.0f;
static const float PUSH  = 0.6f;
static const float LIFT  = 0.25f;

ON_MOD_LOAD()
{
    Events::gameProcessEvent += []()
    {
        if(!CCheat::m_aCheatsActive[CHEAT_MEGA_PUNCH]) return;

        CPlayerPed* player = FindPlayerPed(-1);
        if(!player || !player->IsAlive() || player->bInVehicle) return;

        CPad* pad = CPad::GetPad(0);
        if(!pad || !pad->MeleeAttackJustDown()) return;

        CVehiclePool* pool = CPools::ms_pVehiclePool;
        if(!pool) return;

        CVector from = player->GetPosition();
        CVector fwd  = player->GetForward();

        for(int i = 0; i < pool->GetSize(); ++i)
        {
            CVehicle* veh = pool->GetAt(i);
            if(!veh) continue;

            CVector d = veh->GetPosition() - from;
            if(d.Magnitude() > REACH) continue;
            if(d.x * fwd.x + d.y * fwd.y <= 0.0f) continue;

            if(veh->bIsStatic)
            {
                veh->bIsStatic = false;
                veh->AddToMovingList();
            }
            veh->m_vecMoveSpeed.x += fwd.x * PUSH;
            veh->m_vecMoveSpeed.y += fwd.y * PUSH;
            veh->m_vecMoveSpeed.z += LIFT;
        }
    };
}