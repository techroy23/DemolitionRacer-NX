#ifndef ANISOTROPIC_FILTER_PROBE_SHADERS_H
#define ANISOTROPIC_FILTER_PROBE_SHADERS_H
/* Probe-only programs. Never substitutes for the unchanged canonical replay. */
static const char anisotropic_probe_decode_shader[] =
"#version 310 es\n"
"precision highp float; precision highp int;\n"
"layout(local_size_x=8,local_size_y=8) in;\n"
"layout(std430,binding=0) readonly buffer Source { uint packedVram[]; };\n"
"layout(std430,binding=1) buffer Generation { uint outputWords[]; };\n"
"layout(rgba8,binding=0) writeonly uniform highp image2D decodedImage;\n"
"uint halfword(uint address) {return (packedVram[address/2u] >> ((address&1u)*16u))&65535u;}\n"
"void main(){uvec2 p=gl_GlobalInvocationID.xy;\n"
" if(all(equal(p,uvec2(0)))) atomicAdd(outputWords[24576],1u);\n"
" uint indices=halfword(p.y*1024u+p.x/4u);\n"
" uint index=(indices>>((p.x&3u)*4u))&15u;\n"
" uint color=halfword(256u*1024u+index);\n"
" vec3 rgb=vec3(color&31u,(color>>5u)&31u,(color>>10u)&31u)/31.0;\n"
" imageStore(decodedImage,ivec2(p),vec4(rgb,1.0));}\n";
static const char anisotropic_probe_mip_shader[] =
"#version 310 es\n"
"precision highp float; precision highp int;\n"
"layout(local_size_x=8,local_size_y=8) in;\n"
"layout(rgba8,binding=0) readonly uniform highp image2D sourceImage;\n"
"layout(rgba8,binding=1) writeonly uniform highp image2D destinationImage;\n"
"layout(std430,binding=1) buffer Generation { uint outputWords[]; };\n"
"uniform uint mipLevel;\n"
"void main(){ivec2 p=ivec2(gl_GlobalInvocationID.xy);\n"
" if(any(greaterThanEqual(p,imageSize(destinationImage))))return;\n"
" if(all(equal(p,ivec2(0)))) atomicAdd(outputWords[24576u+mipLevel],1u);\n"
" ivec2 s=p*2; vec4 color=imageLoad(sourceImage,s)+imageLoad(sourceImage,s+ivec2(1,0))\n"
" +imageLoad(sourceImage,s+ivec2(0,1))+imageLoad(sourceImage,s+ivec2(1,1));\n"
" imageStore(destinationImage,p,color*0.25);}\n";
static const char anisotropic_probe_sample_shader[] =
"#version 310 es\n"
"precision highp float; precision highp int;\n"
"layout(local_size_x=8,local_size_y=8) in;\n"
"layout(binding=0) uniform highp sampler2D decodedTexture;\n"
"layout(std430,binding=1) writeonly buffer Output {uint pixels[];};\n"
"uniform int panel; uniform int equalDepth; uniform int diagonal;\n"
"void main(){uvec2 p=gl_GlobalInvocationID.xy; vec2 position=vec2(p)+0.5;\n"
/* Triangle selection preserves the two original quad diagonals. Numerator and
 * reciprocal-depth planes match on their shared edge; no subdivision. */
" bool first=diagonal==0 ? position.x/128.0+position.y/64.0<1.0 : position.y/64.0<position.x/128.0;\n"
" vec2 a=vec2(0),b=vec2(128,0),c=vec2(0,64);\n"
" if(diagonal==0 && !first){a=vec2(128,64);b=vec2(0,64);c=vec2(128,0);}\n"
" if(diagonal!=0){a=vec2(0);b=first?vec2(128,0):vec2(128,64);c=first?vec2(128,64):vec2(0,64);}\n"
" float area=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);\n"
" vec2 gradB=vec2(c.y-a.y,a.x-c.x)/area,gradC=vec2(a.y-b.y,b.x-a.x)/area;\n"
" float wB=dot(position-a,gradB),wC=dot(position-a,gradC),wA=1.0-wB-wC;\n"
" vec2 nA=a*vec2(1.0/128.0,4.0/64.0),nB=b*vec2(1.0/128.0,4.0/64.0),nC=c*vec2(1.0/128.0,4.0/64.0);\n"
" float depthSlope=equalDepth!=0?0.0:0.75/64.0;\n"
" float dA=1.0+a.y*depthSlope,dB=1.0+b.y*depthSlope,dC=1.0+c.y*depthSlope;\n"
" vec2 numerator=wA*nA+wB*nB+wC*nC;float denominator=wA*dA+wB*dB+wC*dC;\n"
" vec2 nx=(nB-nA)*gradB.x+(nC-nA)*gradC.x,ny=(nB-nA)*gradB.y+(nC-nA)*gradC.y;\n"
" float dx=(dB-dA)*gradB.x+(dC-dA)*gradC.x,dy=(dB-dA)*gradB.y+(dC-dA)*gradC.y;\n"
" vec2 uv=numerator/denominator;\n"
" vec2 gx=(nx*denominator-numerator*dx)/(denominator*denominator);\n"
" vec2 gy=(ny*denominator-numerator*dy)/(denominator*denominator);\n"
" vec4 color=textureGrad(decodedTexture,uv,gx,gy);\n"
" pixels[uint(panel)*8192u+p.y*128u+p.x]=packUnorm4x8(color);}\n";
#endif
