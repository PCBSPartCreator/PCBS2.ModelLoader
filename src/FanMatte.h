#pragma once
#include "model.h"
// Only this F120 export uses the constant white plastic mask.
inline bool TestMatteSurface(const std::wstring& id,const MaterialDef& mat)
{
    return id==L"PCBS1_Case_Fan_ARCTIC_22" &&
           mat.mask=="tex_01_mask.png" && mat.baseColor.empty() &&
           mat.normal.empty() && mat.emissive.empty() && mat.tint[3]==1.0f;
}

