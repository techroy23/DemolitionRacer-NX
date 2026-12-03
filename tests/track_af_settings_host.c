#include "diagnostics.h"
#include <assert.h>
#include <string.h>
static DiagnosticSettings parse(const char *path,const char *text){
    FILE *f=fopen(path,"w+b");assert(f);assert(fwrite(text,1,strlen(text),f)==strlen(text));rewind(f);
    DiagnosticSettings s;assert(diagnostics_parse_settings(f,&s));assert(fclose(f)==0);return s;
}
int main(int argc,char **argv){
    assert(argc==2);char line[256];DiagnosticSettings s=parse(argv[1],"");
    assert(diagnostics_track_af_request(&s)==0 && !diagnostics_setting_line(&s,7,line,sizeof line));
    s=parse(argv[1],"ANISOTROPIC_FILTER: x16\n");assert(diagnostics_track_af_request(&s)==16);
    assert(diagnostics_setting_line(&s,7,line,sizeof line));assert(strstr(line,"pending-context") && strstr(line,"unmeasured"));
    s=parse(argv[1],"ANISOTROPIC_FILTER: x1\n");assert(diagnostics_track_af_request(&s)==1);
    assert(diagnostics_setting_line(&s,7,line,sizeof line) && strstr(line,"requested=x1"));
    s=parse(argv[1],"LOG: false\nANISOTROPIC_FILTER: x32\nMSAA: x4\nTESSELLATION: x2\n");
    assert(s.level==DIAGNOSTICS_OFF && diagnostics_track_af_request(&s)==32);
    assert(diagnostics_setting_line(&s,8,line,sizeof line) && strstr(line,"ignored"));
    assert(diagnostics_setting_line(&s,9,line,sizeof line) && strstr(line,"ignored"));
    const char *invalid[]={"ANISOTROPIC_FILTER: OFF\n","ANISOTROPIC_FILTER: x64\n",
        "ANISOTROPIC_FILTER:x16\n","ANISOTROPIC_FILTER: x16\nANISOTROPIC_FILTER: x2\n"};
    for(unsigned i=0;i<4;++i){s=parse(argv[1],invalid[i]);assert(!diagnostics_track_af_request(&s));
        assert(diagnostics_setting_line(&s,7,line,sizeof line) && strstr(line,"runtime=OFF"));}
    puts("AF settings defaults/sanitization/LOG false/ignored MSAA-TESSELLATION=PASS");return 0;
}
