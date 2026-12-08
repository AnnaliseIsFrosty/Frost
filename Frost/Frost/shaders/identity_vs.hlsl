// Most basic shader, essentially just renders mesh blank

cbuffer cbPerObject : register(b0)
{
    float4x4 gWorld;
    float4x4 gWorldViewProj;
    float4 time;
    float4 pulseColor;
};

cbuffer cbPass : register(b1)
{
    float4x4 gView;
    float4x4 gInvView;
    float4x4 gProj;
    float4x4 gInvProj;
    float4x4 gViewProj;
    float4x4 gInvViewProj;
    float3 gEyePosW;
    float cbPerObjectPad1;
    float2 gRenderTargetSize;
    float2 gInvRenderTargetSize;
    float gNearZ;
    float gFarZ;
    float gTotalTime;
    float gDeltaTime;
}

struct InputType
{
    float3 pos : POSITION;
    float4 color : COLOR;
};

struct OutputType
{
    float4 pos : SV_POSITION;
    float4 color : COLOR;
};

OutputType VS(InputType input)
{
    OutputType output;
    
    // Transform to homogenous clip space
    output.pos = mul(float4(input.pos, 1.0f), gWorld);
    output.pos = mul(output.pos, gViewProj);
    
    // Pass vertex colour to pixel shader
    output.color = input.color;
    
    return output;
}