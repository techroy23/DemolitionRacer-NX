// Inserted only into the explicitly requested presentation AF variant.
layout(binding=0) uniform highp sampler2D afImage;
layout(std430,binding=4) buffer AfState { uint afState[]; };
uniform bool afUse;
uniform uint afPage,afClut,afJobBase;
uint trackAfTexel(uint x,uint y){
    if(!afUse || JOB(OP)!=2u || (JOB(FLAGS)&5u)!=1u || JOB(WIN)!=0u ||
       (JOB(TP)&415u)!=afPage || JOB(CL)!=afClut || JOB(56u)==0u ||
       JOB(49u)==0u || JOB(52u)==0u || JOB(55u)==0u)return 0u;
    if(afState[0]!=0u){if(atomicAdd(afState[4],1u)==4294967295u)atomicOr(afState[5],1u);return 0u;}
    ivec2 origin=perspectivePosition(0u),ab=perspectivePosition(1u)-origin,ac=perspectivePosition(2u)-origin;
    float area=float(crossProduct(ab,ac));if(area==0.0)return 0u;
    vec2 gb=vec2(ac.y,-ac.x)/area,gc=vec2(-ab.y,ab.x)/area,point=vec2(ivec2(int(x),int(y))-origin);
    float wb=dot(point,gb),wc=dot(point,gc);vec3 weights=vec3(1.0-wb-wc,wb,wc);
    vec3 iz=1.0/vec3(JOB(49u),JOB(52u),JOB(55u));
    uint ua=JOB(48u),ub=JOB(51u),uc=JOB(54u);
    vec2 na=vec2(ua&255u,(ua>>8u)&255u)*iz.x,nb=vec2(ub&255u,(ub>>8u)&255u)*iz.y,nc=vec2(uc&255u,(uc>>8u)&255u)*iz.z;
    vec2 n=na*weights.x+nb*weights.y+nc*weights.z;float d=dot(weights,iz);if(d<=0.0)return 0u;
    vec2 nx=(nb-na)*gb.x+(nc-na)*gc.x,ny=(nb-na)*gb.y+(nc-na)*gc.y;
    float dx=(iz.y-iz.x)*gb.x+(iz.z-iz.x)*gc.x,dy=(iz.y-iz.x)*gb.y+(iz.z-iz.x)*gc.y;
    vec2 uv=n/d,gx=(nx*d-n*dx)/(d*d),gy=(ny*d-n*dy)/(d*d);
    if(any(isnan(uv)) || any(isinf(uv)) || any(isnan(gx)) || any(isinf(gx)) || any(isnan(gy)) || any(isinf(gy)))return 0u;
    vec3 rgb=textureGrad(afImage,(uv+0.5)/256.0,gx/256.0,gy/256.0).rgb;
    uvec3 q=uvec3(clamp(floor(rgb*31.0+0.5),vec3(0),vec3(31)));
    uint id=afJobBase+commandOffset/64u;
    uint old=atomicOr(afState[8u+id/32u],1u<<(id&31u));
    if((old&(1u<<(id&31u)))==0u){if(atomicAdd(afState[2],1u)==4294967295u)atomicOr(afState[5],1u);}
    if(atomicAdd(afState[1],1u)==4294967295u)atomicOr(afState[5],1u);
    return q.x|(q.y<<5u)|(q.z<<10u)|65536u;
}
