#pragma once

#include "ShaderCompat.h"

namespace based
{
    struct ShaderGlobals
    {
        Mat4 matProjection;
        Mat4 matView;
        Vec4 vEyePos;
        float fTime;
    }
}