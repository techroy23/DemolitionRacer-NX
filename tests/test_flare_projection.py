"""Byte-diff actual flare producer against c249b899 with controlled GTE input.
This tests packet/projection instrumentation, not real scene projection timing.
"""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
def function(source,signature):
    start=source.index(signature)
    return source[start:source.index('\n}\n',start)+3]
class FlareProjectionTest(unittest.TestCase):
    def test_original_game_bytes_and_calls_with_diagnostic_on_and_off(self):
        candidate=(ROOT/'src/game_race_flare.c').read_text()
        baseline=subprocess.check_output(['git','show','c249b899bcda93bd78f60e4f15e851134950ea69:src/game_race_flare.c'],cwd=ROOT).decode().replace('\r\n','\n')
        helpers=''
        for signature in ('static uint32 flare_shift(','static uint32 flare_half(','static uint32 flare_signed_half(','static void flare_link(','static void flare_quad(','static void flare_move('):
            body=function(candidate,signature)
            self.assertEqual(body,function(baseline,signature))
            helpers+=body
        harness=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "race_correlation.h"
#define AP_SWITCH 1
typedef uint32_t uint32;
typedef int32_t sint32;
typedef uint16_t uint16;
typedef int16_t sint16;
typedef uint8_t uint8;
typedef struct {sint16 vx,vy,vz,pad;} SVECTOR;
typedef struct {sint16 m[3][3],pad;sint32 t[3];} MATRIX;
typedef struct {sint16 x,y,w,h;} PSX_RECT;
static _Alignas(16) uint8 memory[2*1024*1024],expected[2*1024*1024];
static __attribute__((noinline)) void *psx_addr(uint32 address,size_t bytes) {address&=0x1fffffu;assert(bytes<=sizeof memory-address);return memory+address;}
#define R32(a) (*(uint32 *)psx_addr((a),4))
#define R16(a) (*(uint16 *)psx_addr((a),2))
#define R8(a) (*(uint8 *)psx_addr((a),1))
static unsigned calls[7],events;
static bool diagnostic;
static sint32 projection_depth,projection_screen,projection_flags;
static uint32 last_values[6];
static uint64_t xport_timer_get(void) {return 123;}
bool switch_race_correlation_active(void) {return diagnostic;}
void switch_race_correlation_event(RaceCorrelationKind kind,uint64_t time,uint32 a,uint32 b,uint32 c,uint32 d,uint32 e,uint32 f) {
    assert(time==123);++events;
    last_values[0]=a;last_values[1]=b;last_values[2]=c;last_values[3]=d;last_values[4]=e;last_values[5]=f;
    assert(kind==RACE_CORRELATION_PROJECTION || kind==RACE_CORRELATION_COPY_PACKET);
}
static void ClearOTagPSX(uint32 a,uint32 b,uint32 c,uint32 d,uint32 e,uint32 f,uint32 g) {(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;++calls[0];}
static void SetRotMatrix(MATRIX *matrix) {(void)matrix;++calls[1];}
static void SetTransMatrix(MATRIX *matrix) {(void)matrix;++calls[2];}
static sint32 gte_project_full_depth(SVECTOR *point,sint32 *screen,sint32 *flags) {(void)point;++calls[3];*screen=projection_screen;*flags=projection_flags;return projection_depth;}
static uint32 dr_race_motion_sqrt(uint32 value) {(void)value;++calls[4];return 0;}
static uint32 sub_80043450(uint32 x,uint32 z) {(void)x;(void)z;++calls[5];return 0;}
static sint32 draft_agent3_missing_800437EC(uint32 angle) {(void)angle;++calls[6];return 4096;}
static sint32 draft_agent3_missing_8004388C(uint32 angle) {(void)angle;++calls[6];return 0;}
'''
        source=harness+helpers+function(baseline,'void game_800B3924(').replace('void game_800B3924(','static void baseline_flare(',1)+function(candidate,'void game_800B3924(')+r'''
static void prepare(unsigned bank,unsigned condition) {
    memset(memory,0,sizeof memory);memset(calls,0,sizeof calls);events=0;
    R32(0x80065128u)=bank;R32(0x80064C08u)=1;R32(0x8006511Cu)=320;R32(0x80065120u)=240;
    R32(0x80065118u)=0x80090000u;R16(0x8009000Au)=bank?264:8;
    R32(0x80090070u)=0x80100000u;R32(0x800654F0u)=32;
    R16(0x800BF898u)=condition==1?0:1;
    *(PSX_RECT *)psx_addr(0x8008BC50u,8)=(PSX_RECT){0,0,16,16};
    R32(0x80064A44u)=condition==0;
    projection_depth=condition==2?-1:256;
    projection_screen=condition==3?400|(60<<16):condition==4?60|((-20&65535)<<16):64|(60<<16);
    projection_flags=0x123456;
    for(unsigned index=0;index<8;++index) {R16(0x800C7108u+index*84u)=16;R16(0x800C710Au+index*84u)=16;}
}
int main(void) {
    for(unsigned bank=0;bank<2;++bank) for(unsigned condition=0;condition<6;++condition) {
        prepare(bank,condition);diagnostic=false;baseline_flare();
        memcpy(expected,memory,sizeof memory);unsigned original_calls[7];memcpy(original_calls,calls,sizeof calls);
        for(unsigned mode=0;mode<2;++mode) {
            prepare(bank,condition);diagnostic=mode!=0;game_800B3924();
            assert(!memcmp(expected,memory,sizeof memory));
            assert(!memcmp(original_calls,calls,sizeof calls));
            if(!mode) assert(!events);
            else {
                assert(events==(condition<2?1u:condition<5?2u:3u));
                if(condition==5) {
                    assert(last_values[0]==bank && last_values[3]==624);
                    assert(last_values[1]==(56u|((bank?316u:60u)<<16)));
                    assert(last_values[2]==(16u|(16u<<16)));
                }
            }
        }
    }
    puts("Actual flare producer: full 2MiB guest bytes/call counts, rejection/projection flags, copy packet, both origins and diagnostic off/on passed (controlled GTE input)");
}
'''
        with tempfile.TemporaryDirectory() as directory:
            path=Path(directory);(path/'flare.c').write_text(source)
            subprocess.run([os.environ.get('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-O2','-fwrapv','-I'+str(ROOT/'src/platform/switch'),str(path/'flare.c'),'-o',str(path/'flare.exe')],check=True)
            subprocess.run([str(path/'flare.exe')],check=True)
if __name__=='__main__':unittest.main()
