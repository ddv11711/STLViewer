// Orthographic projection. Model and normals use a right-handed view space.
cbuffer Frame : register(b0)
{
    row_major float4x4 rotation;
    float2 scale;
    float2 shift;
    float2 viewport;
    float radiusPx;
    float darkTheme;
};

struct Vertex
{
    float4 clip : SV_POSITION;
    float3 view : TEXCOORD0;
};

Vertex modelVS(float3 p : POSITION)
{
    Vertex output;
    output.view = mul(float4(p,1), rotation).xyz;
    output.clip = float4(output.view.xy * scale + shift, 0.5 - output.view.z*0.45, 1);
    return output;
}

float4 surfacePS(Vertex input) : SV_TARGET
{
    float3 p = input.view;
    // In screen coordinates Y points downwards. Face both sides toward the camera.
    float3 n = normalize(cross(ddy(p), ddx(p)));
    return float4(n.xy, p.z, 1);
}

float4 screenVS(uint id : SV_VertexID) : SV_POSITION
{
    return float4(id == 1 ? 3 : -1, id == 2 ? 3 : -1, 0, 1);
}

Texture2D<float4> surface : register(t0);

float ambientVisibility(int2 px, float3 n, float z)
{
    // A spiral of screen-space depth samples darkens holes and recessed faces.
    const int count = 20;
    float distancePx = clamp(radiusPx * 0.24, 6, 90);
    float theta = frac(52.982 * frac(dot(float2(px),float2(0.06711056,0.00583715))))*6.283185;
    float2 dir = float2(cos(theta),sin(theta));
    float result = 0;
    [loop] for (int i=0; i<count; ++i)
    {
        float2 offset = round(dir*(1 + distancePx*(float(i)+0.4)/count));
        float4 other = surface.Load(int3(px+int2(offset),0));
        float3 v = float3(offset.x,-offset.y,(other.z/max(other.w,0.01)-z)*radiusPx);
        float len = max(0.001,length(v));
        float facing = saturate(dot(n,v)/len - 0.045);
        float attenuation = saturate(1-len/(distancePx*1.65));
        result += other.w*facing*attenuation;
        dir = float2(dir.x*(-0.73737)-dir.y*0.67549,dir.x*0.67549-dir.y*0.73737);
    }
    return max(0.34,1.0-result*(2.15/count));
}

float4 lightingPS(float4 pos : SV_POSITION) : SV_TARGET
{
    int2 px = int2(pos.xy);
    float2 xy = (pos.xy/viewport - float2(0.47,0.40));
    float3 center = lerp(float3(0.985,0.990,0.999),float3(0.095,0.105,0.122),darkTheme);
    float3 edge = lerp(float3(0.850,0.884,0.927),float3(0.002,0.004,0.009),darkTheme);
    float3 background = lerp(center,edge,saturate(1.65*dot(xy,xy) + xy.y*0.18));
    float4 s = surface.Load(int3(px,0));
    if(s.w < 0.001) return float4(background,1);
    s.xyz /= s.w;
    float3 n = normalize(float3(s.xy, sqrt(saturate(1-dot(s.xy,s.xy)))));
    float visibility = ambientVisibility(px,n,s.z);
    const float3 view = float3(0,0,1);
    const float3 key = normalize(float3(-0.57,0.74,0.75));
    const float3 fill = normalize(float3(0.9,0.15,0.42));
    const float3 rim = normalize(float3(0.45,0.8,-0.65));
    float3 base = float3(0.155,0.455,0.708);
    float diffuse = 0.47 + 0.53*saturate(dot(n,key)) + 0.26*saturate(dot(n,fill))
                          + 0.19*saturate(dot(n,rim)) + 0.09*n.y;
    float3 color = base*diffuse;
    float specular = 0.32*pow(saturate(dot(n,normalize(key+view))),34)
                   + 0.24*pow(saturate(dot(n,normalize(rim+view))),23)
                   + 0.09*pow(saturate(dot(n,normalize(fill+view))),15);
    float fresnel = pow(1-saturate(n.z),3);
    // Broad studio light, fixed in view space so bevels catch light during rotation.
    float3 reflected = reflect(-view,n);
    float band = abs(dot(reflected,normalize(float3(0.78,0.10,0.36)))+xy.x*0.52-0.085);
    float strip = 0.17*(1-smoothstep(0.02,0.22,band))*saturate(0.52+reflected.y);
    color += float3(0.84,0.94,1.0)*(specular+strip+0.22*fresnel);
    color *= (0.97+0.1*s.z)*visibility;
    // Preserve the silhouette of shadowed sides against the black background.
    color += darkTheme*float3(0.022,0.047,0.070)*(1-saturate(dot(n,key)));
    return float4(lerp(background,saturate(color),s.w),1);
}

