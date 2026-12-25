#pragma once
#include <stdint.h>

struct CVector {
    float x, y, z;
};

struct CCamera;
struct EmuShader;

enum eEntityType {
    ENTITY_TYPE_NOTHING = 0,
    ENTITY_TYPE_BUILDING = 1,
    ENTITY_TYPE_VEHICLE = 2,
    ENTITY_TYPE_PED = 3,
    ENTITY_TYPE_OBJECT = 4,
    ENTITY_TYPE_DUMMY = 5,
    ENTITY_TYPE_NOTINPOOLS = 6
};

struct CEntity {
    char pad_0[0x22];
    int16_t m_nModelIndex;
    char pad_24[0x12];
    uint8_t m_nType : 3;
};

class ES2Shader {
public:
    uint32_t nShaderId;
};