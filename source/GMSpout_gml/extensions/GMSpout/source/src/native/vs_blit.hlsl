// GMSpout: copies a picture to a render target of any size and 4-channel format, with an alpha mode. No vertex buffer.
// Compiled into vs_blit.h by tools/windows/shaders.ps1 (fxc, vs_4_0 / ps_4_0).
Texture2D picture : register(t0);
SamplerState smp : register(s0);
cbuffer Params : register(b0)
{
    int alpha_mode;  // SpoutAlpha
    int3 unused;
};

struct V
{
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

V vs_main(uint id : SV_VertexID)
{
    V o;
    o.uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}

float4 ps_main(V i) : SV_Target
{
    float4 c = picture.Sample(smp, i.uv);
    if (alpha_mode == 1) c.a = 1;
    else if (alpha_mode == 2) c.rgb *= c.a;
    else if (alpha_mode == 3) c.rgb = c.a > 0 ? c.rgb / c.a : 0;
    return c;
}
