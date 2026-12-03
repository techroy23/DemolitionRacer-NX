#ifndef RACE_TRACK_AF_SHADERS_H
#define RACE_TRACK_AF_SHADERS_H
static const char track_af_decode_source[]=
"#version 310 es\nprecision highp float;precision highp int;\n"
"layout(local_size_x=8,local_size_y=8) in;\n"
"layout(std430,binding=0) readonly buffer Vram {uint vram[];};\n"
"layout(std430,binding=4) buffer AfState {uint afState[];};\n"
"layout(rgba8,binding=0) writeonly uniform highp image2D decodedImage;\n"
"uniform uint afPage,afClut;uniform int mode;\n"
"uint wordAt(uint x,uint y){uint w=vram[y*512u+x/2u];return (w>>((x&1u)*16u))&65535u;}\n"
"void main(){uvec2 p=gl_GlobalInvocationID.xy;\n"
"if(mode==1){uint i=gl_WorkGroupID.x*64u+gl_LocalInvocationID.y*8u+gl_LocalInvocationID.x;\n"
"if(i<128u)afState[8u+i]=0u;return;}\n"
"if(mode==2){if(all(equal(p,uvec2(0))))afState[0]=0u;return;}\n"
"uint tp=afPage,depth=(tp>>7u)&3u;uint x=(tp&15u)*64u,y=(tp&16u)*16u;\n"
"uint color;if(depth<2u){uint sh=2u-depth,bits=4u<<depth;\n"
"uint w=wordAt((x+(p.x>>sh))&1023u,y+p.y);\n"
"uint index=(w>>((p.x&((1u<<sh)-1u))*bits))&((1u<<bits)-1u);\n"
"color=wordAt(((afClut&63u)*16u+index)&1023u,(afClut>>6u)&511u);}\n"
"else color=wordAt((x+p.x)&1023u,y+p.y);\n"
"if(color==0u || (color&32768u)!=0u)atomicOr(afState[0],1u);\n"
"if(all(equal(p,uvec2(0)))){if(atomicAdd(afState[3],1u)==4294967295u)atomicOr(afState[5],1u);}\n"
"vec3 rgb=vec3(color&31u,(color>>5u)&31u,(color>>10u)&31u)/31.0;\n"
"imageStore(decodedImage,ivec2(p),vec4(rgb,1.0));}\n";
#endif
