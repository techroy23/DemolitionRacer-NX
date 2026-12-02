/* One bounded standalone GL-thread sink. Never reassign stderr or file handles. */
#include "result_report.h"
#include <stdarg.h>
#include <string.h>
#include <time.h>
static char report[ANISOTROPIC_PROBE_REPORT_CAPACITY];
static size_t report_size;
static int report_truncated;
static unsigned dropped_records,backend_records;
enum { FOOTER_RESERVE=128 };
void anisotropic_probe_report_reset(void){memset(report,0,sizeof report);report_size=0;report_truncated=0;dropped_records=backend_records=0;}
static int record_arguments(const char *format,va_list arguments)
{
    if(report_truncated){++dropped_records;return 0;}
    size_t available=sizeof report-FOOTER_RESERVE-report_size;
    int count=vsnprintf(report+report_size,available,format,arguments);
    if(count<0){report_truncated=1;++dropped_records;return count;}
    if((size_t)count>=available){
        report_size+=available-1;report_truncated=1;++dropped_records;
    }else report_size+=(size_t)count;
    return count;
}
void anisotropic_probe_record(const char *format,...)
{
    va_list arguments;va_start(arguments,format);
    (void)record_arguments(format,arguments);va_end(arguments);
}
int anisotropic_probe_backend_fprintf(FILE *stream,const char *format,...)
{
    va_list arguments;va_start(arguments,format);
    int count;
    if(stream==stderr){++backend_records;count=record_arguments(format,arguments);}
    else count=vfprintf(stream,format,arguments);
    va_end(arguments);return count;
}
int anisotropic_probe_save_report(const char *directory,char *path,size_t capacity)
{
    time_t now=time(NULL);struct tm *stamp=localtime(&now);char date[32];
    if(!stamp || !strftime(date,sizeof date,"%Y-%m-%d_%H-%M-%S",stamp))return 0;
    for(unsigned suffix=0;suffix<100;++suffix){
        int length=snprintf(path,capacity,"%s/AFProbe_%s_%02u.log",directory,date,suffix);
        if(length<0 || (size_t)length>=capacity)return 0;
        FILE *existing=fopen(path,"rb");if(existing){fclose(existing);continue;}
        FILE *file=fopen(path,"wbx");if(!file)return 0;
        char footer[FOOTER_RESERVE];
        int footer_size=snprintf(footer,sizeof footer,"\nreport-truncated=%d dropped-records=%u backend-records=%u\n",report_truncated,dropped_records,backend_records);
        if(footer_size<0 || (size_t)footer_size>=sizeof footer){fclose(file);return 0;}
        int success=fwrite(report,1,report_size,file)==report_size;
        if(fwrite(footer,1,(size_t)footer_size,file)!=(size_t)footer_size)success=0;
        if(fflush(file)!=0)success=0;
        if(fclose(file)!=0)success=0;
        return success;
    }
    return 0;
}
