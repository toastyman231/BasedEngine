#include "ShaderCommon.h"

struct VSInput
{
    float3 vPos;
    float3 vNormal;
    float2 vUV;
};

struct VSOutput
{
    float4 vPos : SV_Position;
    float3 vNormal;
    float2 vUV;
}

[shader("vertex")]
VSOutput VertexMain(VSInput input)
{
    VSOutput output;
    output.vPos = float4(input.vPos, 1.0);
    output.vNormal = input.vNormal;
    output.vUV = input.vUV;
    
    return output;
}

[shader("fragment")]
float4 FragmentMain(VSOutput input)
{
    return float4(input.vUV, 0.0, 1.0);
}