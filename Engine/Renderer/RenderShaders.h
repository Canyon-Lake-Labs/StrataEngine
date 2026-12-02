// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Embedded original GLSL (GL 3.3 core).
#pragma once

namespace strata::shaders {

inline const char* kLitVS = R"GLSL(#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aUV;
uniform mat4 uModel;
uniform mat4 uViewProj;
uniform mat3 uNormalMat;
uniform mat4 uLightVP;
out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
out vec4 vLightPos;
void main(){
    vec4 w = uModel * vec4(aPos,1.0);
    vWorld = w.xyz;
    vNormal = normalize(uNormalMat * aNormal);
    vUV = aUV;
    vLightPos = uLightVP * w;
    gl_Position = uViewProj * w;
}
)GLSL";

inline const char* kLitFS = R"GLSL(#version 330 core
#define MAX_LIGHTS 8
#define PI 3.14159265359
in vec3 vWorld; in vec3 vNormal; in vec2 vUV; in vec4 vLightPos;
out vec4 FragColor;
uniform vec3 uAlbedo; uniform vec3 uEmissive;
uniform float uSpecular; uniform float uShininess; uniform float uUVScale;
uniform float uMetallic; uniform float uRoughness;
uniform sampler2D uTex; uniform int uUseTex;
uniform vec3 uAmbient; uniform vec3 uCamPos;
uniform vec3 uSkyTop; uniform vec3 uSkyHorizon; uniform vec3 uSkyGround;
uniform vec3 uFogColor; uniform float uFogDensity; uniform float uEnvIntensity;
uniform int uLightCount;
uniform int uLightType[MAX_LIGHTS];   // 0 dir, 1 point, 2 spot
uniform vec3 uLightPos[MAX_LIGHTS];
uniform vec3 uLightDir[MAX_LIGHTS];   // direction light travels
uniform vec3 uLightColor[MAX_LIGHTS]; // color*intensity
uniform float uLightRange[MAX_LIGHTS];
uniform float uLightSpotCos[MAX_LIGHTS];
uniform int uShadowLight;             // index of shadow-casting light or -1
uniform sampler2D uShadowMap; uniform int uReceiveShadow;
uniform float uShadowBias; uniform float uShadowSoftness;
uniform float uFlat;                  // 1 => unlit wireframe color
uniform float uSelection;             // 1 => selected object: fresnel rim + faint tint

float shadowFactor(vec3 n, vec3 l){
    if(uShadowLight<0 || uReceiveShadow==0) return 1.0;
    vec3 p = vLightPos.xyz / vLightPos.w * 0.5 + 0.5;
    if(p.z>1.0 || p.x<0.0 || p.x>1.0 || p.y<0.0 || p.y>1.0) return 1.0;
    float bias = max(uShadowBias * (1.0 - 0.8*dot(n,l)), uShadowBias * 0.25);
    vec2 texel = 1.0/vec2(textureSize(uShadowMap,0));
    int radius = uShadowSoftness > 0.35 ? 2 : 1;
    float s=0.0; float wsum=0.0;
    for(int x=-2;x<=2;x++) for(int y=-2;y<=2;y++){
        if(abs(x)>radius || abs(y)>radius) continue;
        float w = 1.0/(1.0 + float(x*x+y*y));
        float d = texture(uShadowMap, p.xy + vec2(x,y)*texel).r;
        s += w * ((p.z - bias) > d ? 0.0 : 1.0);
        wsum += w;
    }
    return s/max(wsum, 1e-4);
}
float D_GGX(float NoH, float a){
    float a2 = a*a;
    float d = NoH*NoH*(a2-1.0)+1.0;
    return a2/(PI*d*d+1e-7);
}
float V_SmithGGX(float NoV, float NoL, float a){
    float a2 = a*a;
    float gv = NoL*sqrt(NoV*NoV*(1.0-a2)+a2);
    float gl = NoV*sqrt(NoL*NoL*(1.0-a2)+a2);
    return 0.5/(gv+gl+1e-6);
}
vec3 F_Schlick(vec3 f0, float u){ return f0 + (1.0-f0)*pow(1.0-u,5.0); }

void main(){
    vec3 base = uAlbedo;
    if(uUseTex==1) base *= texture(uTex, vUV*uUVScale).rgb;
    if(uFlat>0.5){ FragColor = vec4(base,1.0); return; }
    vec3 n = normalize(vNormal);
    if(!gl_FrontFacing) n = -n;
    float metallic = clamp(uMetallic, 0.0, 1.0);
    float rough = clamp(uRoughness, 0.045, 1.0);
    float a = rough*rough;
    vec3 vd = uCamPos - vWorld;
    vec3 v = dot(vd,vd) > 1e-8 ? normalize(vd) : n;
    vec3 f0 = mix(vec3(0.04), base, metallic);
    vec3 diffuseColor = base * (1.0 - metallic);

    // Cheap ambient environment, using the same sky gradient as the sky pass.
    float up = clamp(n.y*0.5+0.5, 0.0, 1.0);
    vec3 env = mix(uSkyGround, mix(uSkyHorizon, uSkyTop, smoothstep(0.45,1.0,up)), smoothstep(0.0,0.8,up));
    vec3 col = diffuseColor * uAmbient * (0.75 + 0.25*n.y) + f0 * env * uEnvIntensity;

    for(int i=0;i<MAX_LIGHTS;i++){
        if(i>=uLightCount) break;
        vec3 l; float att=1.0;
        if(uLightType[i]==0){ l = normalize(-uLightDir[i]); }
        else {
            vec3 d = uLightPos[i]-vWorld; float dist=length(d);
            l = dist > 1e-5 ? d/dist : n;
            float r = max(uLightRange[i],0.01);
            // Inverse-square falloff with a smooth, finite range window.
            float window = clamp(1.0 - pow(dist/r, 4.0), 0.0, 1.0);
            att = (1.0/(1.0 + dist*dist*0.18)) * window*window;
            if(uLightType[i]==2){
                vec3 sd = normalize(uLightDir[i]);
                float c = dot(-l, sd);
                float inner = mix(uLightSpotCos[i], 1.0, 0.55);
                att *= smoothstep(uLightSpotCos[i], inner, c);
            }
        }
        float ndl = max(dot(n,l),0.0);
        float sh = (i==uShadowLight) ? shadowFactor(n,l) : 1.0;
        vec3 hv = l+v;
        float hl = length(hv);
        vec3 h = hl > 1e-5 ? hv/hl : n;
        float ndv = max(dot(n,v),0.001);
        float ndh = max(dot(n,h),0.0);
        float vdh = max(dot(v,h),0.0);
        vec3 F = F_Schlick(f0, vdh);
        float D = D_GGX(ndh, a);
        float V = V_SmithGGX(ndv, max(ndl,0.001), a);
        vec3 spec = F * D * V;
        vec3 kd = (1.0 - F) * (1.0 - metallic);
        col += (kd * diffuseColor / PI + spec) * uLightColor[i] * ndl * att * sh;
    }
    col += uEmissive;

    // Selection treatment: smooth view-angle rim in the editor accent orange
    // plus a faint flat tint so face-on surfaces still read as selected.
    // Added before fog so distant selections fade naturally with the scene.
    if(uSelection > 0.0){
        float rim = pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 2.5);
        col += vec3(1.0, 0.62, 0.12) * uSelection * (0.05 + 0.65*rim);
    }

    float dist = length(uCamPos - vWorld);
    float fog = 1.0 - exp(-max(uFogDensity,0.0)*dist);
    col = mix(col, uFogColor, clamp(fog,0.0,1.0));
    if (!(col.r == col.r) || !(col.g == col.g) || !(col.b == col.b))
        col = diffuseColor * uAmbient;
    FragColor = vec4(max(col, vec3(0.0)),1.0);
}
)GLSL";

inline const char* kDepthVS = R"GLSL(#version 330 core
layout(location=0) in vec3 aPos;
uniform mat4 uModel; uniform mat4 uViewProj;
void main(){ gl_Position = uViewProj * uModel * vec4(aPos,1.0); }
)GLSL";
inline const char* kDepthFS = R"GLSL(#version 330 core
void main(){}
)GLSL";

inline const char* kSkyVS = R"GLSL(#version 330 core
out vec2 vNdc;
void main(){
    vec2 p = vec2((gl_VertexID<<1)&2, gl_VertexID&2);
    vNdc = p*2.0-1.0;
    gl_Position = vec4(vNdc, 1.0, 1.0);
}
)GLSL";
inline const char* kSkyFS = R"GLSL(#version 330 core
in vec2 vNdc; out vec4 FragColor;
uniform mat4 uInvViewProj; uniform vec3 uCamPos;
uniform vec3 uTop; uniform vec3 uHorizon; uniform vec3 uGround;
uniform vec3 uSunDir; uniform vec3 uSunColor;
void main(){
    vec4 a = uInvViewProj*vec4(vNdc,-1.0,1.0);
    vec4 b = uInvViewProj*vec4(vNdc, 1.0,1.0);
    vec3 d = normalize(b.xyz/b.w - a.xyz/a.w);
    float y = clamp(d.y, -1.0, 1.0);
    vec3 c = y>0.0 ? mix(uHorizon,uTop,pow(y,0.55)) : mix(uHorizon,uGround,pow(-y,0.4));
    float sun = pow(max(dot(d, normalize(uSunDir)),0.0), 480.0);
    float halo = pow(max(dot(d, normalize(uSunDir)),0.0), 12.0);
    c += uSunColor * (sun*6.0 + halo*0.08);
    FragColor = vec4(c,1.0);
}
)GLSL";

inline const char* kGridVS = R"GLSL(#version 330 core
uniform mat4 uViewProj; uniform vec3 uCenter; uniform float uExtent;
out vec3 vWorld;
void main(){
    vec2 q[6] = vec2[6](vec2(-1,-1),vec2(1,-1),vec2(1,1),vec2(-1,-1),vec2(1,1),vec2(-1,1));
    vec2 p = q[gl_VertexID]*uExtent;
    vWorld = vec3(uCenter.x+p.x, 0.0, uCenter.z+p.y);
    gl_Position = uViewProj*vec4(vWorld,1.0);
}
)GLSL";
inline const char* kGridFS = R"GLSL(#version 330 core
in vec3 vWorld; out vec4 FragColor;
uniform vec3 uCamPos; uniform float uFade;
float lineAt(vec2 c, float scale){
    vec2 g = c/scale; vec2 w = fwidth(g);
    vec2 a = abs(fract(g-0.5)-0.5)/max(w,vec2(1e-4));
    return 1.0-min(min(a.x,a.y),1.0);
}
void main(){
    float minor = lineAt(vWorld.xz,1.0);
    float major = lineAt(vWorld.xz,10.0);
    float fade = 1.0-clamp(length(vWorld.xz-uCamPos.xz)/uFade,0.0,1.0);
    vec3 col = vec3(0.55); float alpha = (minor*0.18 + major*0.32)*fade;
    vec2 w = fwidth(vWorld.xz)*1.2;
    if(abs(vWorld.x)<w.x){ col=vec3(0.35,0.55,1.0); alpha=max(alpha,0.9*fade); }
    if(abs(vWorld.z)<w.y){ col=vec3(1.0,0.35,0.35); alpha=max(alpha,0.9*fade); }
    if(alpha<0.01) discard;
    FragColor = vec4(col,alpha);
}
)GLSL";

inline const char* kOutlineVS = R"GLSL(#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
uniform mat4 uModel; uniform mat4 uViewProj; uniform mat3 uNormalMat; uniform float uWidth;
void main(){
    vec4 w = uModel*vec4(aPos,1.0);
    vec3 n = normalize(uNormalMat*aNormal);
    gl_Position = uViewProj*vec4(w.xyz+n*uWidth,1.0);
}
)GLSL";
inline const char* kOutlineFS = R"GLSL(#version 330 core
uniform vec3 uColor; out vec4 FragColor;
void main(){ FragColor = vec4(uColor,1.0); }
)GLSL";

inline const char* kLineVS = R"GLSL(#version 330 core
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aCol;
uniform mat4 uViewProj; out vec3 vCol;
void main(){ vCol=aCol; gl_Position=uViewProj*vec4(aPos,1.0); }
)GLSL";
inline const char* kLineFS = R"GLSL(#version 330 core
in vec3 vCol; out vec4 FragColor;
void main(){ FragColor = vec4(vCol,1.0); }
)GLSL";

// --- HDR post chain ---------------------------------------------------------
inline const char* kFullscreenVS = R"GLSL(#version 330 core
out vec2 vUV;
void main(){
    vec2 p = vec2((gl_VertexID<<1)&2, gl_VertexID&2);
    vUV = p;
    gl_Position = vec4(p*2.0-1.0, 0.0, 1.0);
}
)GLSL";

inline const char* kBrightFS = R"GLSL(#version 330 core
in vec2 vUV; out vec4 FragColor;
uniform sampler2D uScene; uniform float uThreshold;
vec3 filmicCurve(vec3 v){
    return ((v*(0.15*v+0.05)+0.004)/(v*(0.15*v+0.5)+0.06)) - 0.02/0.3;
}
vec3 toneMap(vec3 x){
    x = max(x, vec3(0.0));
    if(uToneMapper == 1) return x/(1.0+x);
    if(uToneMapper == 2) return clamp(filmicCurve(x*2.0)/filmicCurve(vec3(11.2)), 0.0, 1.0);
    if(uToneMapper == 3) return clamp(x, 0.0, 1.0);
    return aces(x);
}
void main(){
    vec3 c = texture(uScene, vUV).rgb;
    float l = dot(c, vec3(0.2126,0.7152,0.0722));
    float keep = smoothstep(uThreshold, uThreshold+0.55, l);
    FragColor = vec4(c*keep, 1.0);
}
)GLSL";

inline const char* kBlurFS = R"GLSL(#version 330 core
in vec2 vUV; out vec4 FragColor;
uniform sampler2D uTex; uniform vec2 uDir;
void main(){
    vec3 c = texture(uTex, vUV).rgb * 0.227027;
    c += texture(uTex, vUV + uDir*1.384615).rgb * 0.316216;
    c += texture(uTex, vUV - uDir*1.384615).rgb * 0.316216;
    c += texture(uTex, vUV + uDir*3.230769).rgb * 0.070270;
    c += texture(uTex, vUV - uDir*3.230769).rgb * 0.070270;
    FragColor = vec4(c,1.0);
}
)GLSL";

// Screen-space ambient occlusion. Reconstructs view-space position from the
// scene depth texture, normals from screen derivatives, then tests a small
// hemisphere kernel (rotated per pixel by interleaved gradient noise, so the
// result is deterministic and needs no noise texture). Outputs AO in [0,1]
// (1 = unoccluded); sky/far depth and any failed reconstruction yield 1.
inline const char* kSsaoFS = R"GLSL(#version 330 core
in vec2 vUV; out vec4 FragColor;
uniform sampler2D uDepth;
uniform mat4 uProj; uniform mat4 uInvProj;
uniform float uRadius; uniform float uBias;
const int KERNEL = 12;
vec3 viewPos(vec2 uv, float d){
    vec4 p = uInvProj * vec4(uv*2.0-1.0, d*2.0-1.0, 1.0);
    return p.xyz / (abs(p.w) > 1e-8 ? p.w : 1e-8);
}
void main(){
    float d = texture(uDepth, vUV).r;
    if(d >= 0.99999 || d <= 0.0){ FragColor = vec4(1.0); return; }
    vec3 P = viewPos(vUV, d);
    vec3 n = cross(dFdx(P), dFdy(P));
    float nl = length(n);
    if(!(nl > 1e-12) || any(isnan(P))){ FragColor = vec4(1.0); return; }
    n /= nl;
    // Per-pixel rotation angle (interleaved gradient noise, no textures).
    float ang = 6.2831853 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    vec3 rv = vec3(cos(ang), sin(ang), 0.0);
    vec3 t = normalize(rv - n * dot(rv, n));
    if(any(isnan(t))) t = normalize(cross(n, abs(n.x) > 0.9 ? vec3(0,1,0) : vec3(1,0,0)));
    vec3 b = cross(n, t);
    mat3 tbn = mat3(t, b, n);
    float occ = 0.0;
    for(int i = 0; i < KERNEL; ++i){
        // Golden-angle hemisphere, samples bunched toward the origin.
        float fi = (float(i) + 0.5) / float(KERNEL);
        float phi = float(i) * 2.39996323;
        float ct = sqrt(1.0 - fi);
        float st = sqrt(fi);
        vec3 k = vec3(cos(phi)*st, sin(phi)*st, ct);
        float sc = mix(0.1, 1.0, fi*fi);
        vec3 sp = P + tbn * k * (sc * uRadius);
        vec4 clip = uProj * vec4(sp, 1.0);
        if(abs(clip.w) < 1e-8) continue;
        vec2 uv = clip.xy / clip.w * 0.5 + 0.5;
        if(uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) continue;
        float sd = texture(uDepth, uv).r;
        if(sd >= 0.99999) continue;
        float sz = viewPos(uv, sd).z;
        // Scene surface in front of the sample point => the sample is occluded.
        float range = smoothstep(0.0, 1.0, uRadius / max(abs(P.z - sz), 1e-4));
        occ += (sz >= sp.z + uBias ? 1.0 : 0.0) * range;
    }
    float ao = 1.0 - occ / float(KERNEL);
    FragColor = vec4(vec3(clamp(ao, 0.0, 1.0)), 1.0);
}
)GLSL";

inline const char* kPostFS = R"GLSL(#version 330 core
in vec2 vUV; out vec4 FragColor;
uniform sampler2D uScene; uniform sampler2D uBloom; uniform sampler2D uAO;
uniform vec2 uTexel; uniform float uAOStrength;
uniform float uExposure; uniform float uBloomStrength;
uniform float uFXAA; uniform float uVignette; uniform float uSharpen;
uniform int uToneMapper;
float luma(vec3 c){ return dot(c, vec3(0.2126,0.7152,0.0722)); }
vec3 aces(vec3 x){
    return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14), 0.0, 1.0);
}
void main(){
    vec3 c = texture(uScene, vUV).rgb;
    if(uFXAA > 0.5){
        vec3 n = texture(uScene, vUV + vec2(0.0, uTexel.y)).rgb;
        vec3 s = texture(uScene, vUV - vec2(0.0, uTexel.y)).rgb;
        vec3 e = texture(uScene, vUV + vec2(uTexel.x, 0.0)).rgb;
        vec3 w = texture(uScene, vUV - vec2(uTexel.x, 0.0)).rgb;
        float lc = luma(c), ln = luma(n), ls = luma(s), le = luma(e), lw = luma(w);
        float mn = min(lc, min(min(ln,ls), min(le,lw)));
        float mx = max(lc, max(max(ln,ls), max(le,lw)));
        if(mx-mn > 0.12){
            vec3 avg = (n+s+e+w)*0.25;
            c = mix(c, avg, clamp((mx-mn)*0.6, 0.0, 0.55));
        }
    }
    if(uSharpen > 0.0){
        vec3 n = texture(uScene, vUV + vec2(0.0, uTexel.y)).rgb;
        vec3 s = texture(uScene, vUV - vec2(0.0, uTexel.y)).rgb;
        vec3 e = texture(uScene, vUV + vec2(uTexel.x, 0.0)).rgb;
        vec3 w = texture(uScene, vUV - vec2(uTexel.x, 0.0)).rgb;
        vec3 lo = min(c, min(min(n,s), min(e,w)));
        vec3 hi = max(c, max(max(n,s), max(e,w)));
        // Unsharp mask, clamped to the neighbourhood range to avoid halos.
        c = clamp(c + (c - (n+s+e+w)*0.25) * uSharpen, lo, hi);
    }
    // AO modulates the scene radiance before bloom/tonemapping. Scene alpha is
    // 0 for world pixels and 1 for the viewmodel, which has no AO of its own.
    if(uAOStrength > 0.0){
        float a = texture(uScene, vUV).a;
        float ao = texture(uAO, vUV).r;
        ao = mix(clamp(ao, 0.0, 1.0), 1.0, a);
        c *= mix(1.0, ao, uAOStrength);
    }
    c += texture(uBloom, vUV).rgb * uBloomStrength;
    c = toneMap(c * uExposure);
    c = pow(c, vec3(1.0/2.2));
    float vig = smoothstep(0.95, 0.35, length(vUV-0.5));
    c *= mix(1.0, vig, uVignette);
    FragColor = vec4(c,1.0);
}
)GLSL";

} // namespace strata::shaders
