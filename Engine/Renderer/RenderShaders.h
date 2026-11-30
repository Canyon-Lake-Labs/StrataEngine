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
in vec3 vWorld; in vec3 vNormal; in vec2 vUV; in vec4 vLightPos;
out vec4 FragColor;
uniform vec3 uAlbedo; uniform vec3 uEmissive;
uniform float uSpecular; uniform float uShininess; uniform float uUVScale;
uniform sampler2D uTex; uniform int uUseTex;
uniform vec3 uAmbient; uniform vec3 uCamPos;
uniform int uLightCount;
uniform int uLightType[MAX_LIGHTS];   // 0 dir, 1 point, 2 spot
uniform vec3 uLightPos[MAX_LIGHTS];
uniform vec3 uLightDir[MAX_LIGHTS];   // direction light travels
uniform vec3 uLightColor[MAX_LIGHTS]; // color*intensity
uniform float uLightRange[MAX_LIGHTS];
uniform float uLightSpotCos[MAX_LIGHTS];
uniform int uShadowLight;             // index of shadow-casting light or -1
uniform sampler2D uShadowMap; uniform int uReceiveShadow;
uniform float uFlat;                  // 1 => unlit wireframe color
float shadowFactor(vec3 n, vec3 l){
    if(uShadowLight<0 || uReceiveShadow==0) return 1.0;
    vec3 p = vLightPos.xyz / vLightPos.w * 0.5 + 0.5;
    if(p.z>1.0) return 1.0;
    float bias = max(0.0015*(1.0-dot(n,l)), 0.0004);
    vec2 texel = 1.0/vec2(textureSize(uShadowMap,0));
    float s=0.0;
    for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++){
        float d = texture(uShadowMap, p.xy + vec2(x,y)*texel).r;
        s += (p.z - bias) > d ? 0.0 : 1.0;
    }
    return s/9.0;
}
void main(){
    vec3 base = uAlbedo;
    if(uUseTex==1) base *= texture(uTex, vUV*uUVScale).rgb;
    if(uFlat>0.5){ FragColor = vec4(base,1.0); return; }
    vec3 n = normalize(vNormal);
    if(!gl_FrontFacing) n = -n;
    vec3 v = normalize(uCamPos - vWorld);
    vec3 col = base * uAmbient;
    for(int i=0;i<MAX_LIGHTS;i++){
        if(i>=uLightCount) break;
        vec3 l; float att=1.0;
        if(uLightType[i]==0){ l = normalize(-uLightDir[i]); }
        else {
            vec3 d = uLightPos[i]-vWorld; float dist=length(d); l = d/max(dist,1e-4);
            float r = max(uLightRange[i],0.01);
            att = clamp(1.0-(dist*dist)/(r*r),0.0,1.0); att*=att;
            if(uLightType[i]==2){
                float c = dot(-l, normalize(uLightDir[i]));
                att *= smoothstep(uLightSpotCos[i], mix(uLightSpotCos[i],1.0,0.15), c);
            }
        }
        float ndl = max(dot(n,l),0.0);
        float sh = (i==uShadowLight) ? shadowFactor(n,l) : 1.0;
        vec3 h = normalize(l+v);
        float spec = ndl>0.0 ? pow(max(dot(n,h),0.0), uShininess)*uSpecular : 0.0;
        col += (base*ndl + vec3(spec)) * uLightColor[i] * att * sh;
    }
    col += uEmissive;
    col = pow(col, vec3(1.0/2.2));
    FragColor = vec4(col,1.0);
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
void main(){
    vec4 a = uInvViewProj*vec4(vNdc,-1.0,1.0);
    vec4 b = uInvViewProj*vec4(vNdc, 1.0,1.0);
    vec3 d = normalize(b.xyz/b.w - a.xyz/a.w);
    vec3 c = d.y>0.0 ? mix(uHorizon,uTop,pow(clamp(d.y,0.0,1.0),0.55))
                     : mix(uHorizon,uGround,pow(clamp(-d.y,0.0,1.0),0.4));
    FragColor = vec4(pow(c,vec3(1.0/2.2)),1.0);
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
    vec3 col = vec3(0.55); float alpha = (minor*0.22 + major*0.35)*fade;
    vec2 w = fwidth(vWorld.xz)*1.2;
    if(abs(vWorld.x)<w.x){ col=vec3(0.35,0.55,1.0); alpha=max(alpha,0.9*fade); }   // Z axis
    if(abs(vWorld.z)<w.y){ col=vec3(1.0,0.35,0.35); alpha=max(alpha,0.9*fade); }  // X axis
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

} // namespace strata::shaders
