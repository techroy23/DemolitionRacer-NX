#ifndef ANISOTROPIC_PROBE_RESULT_REPORT_H
#define ANISOTROPIC_PROBE_RESULT_REPORT_H
#include <stdio.h>
#include <stddef.h>
#define ANISOTROPIC_PROBE_REPORT_CAPACITY 12288u
/* Single standalone GL thread only; no process stderr handle reassignment. */
void anisotropic_probe_report_reset(void);
void anisotropic_probe_record(const char *format,...);
int anisotropic_probe_backend_fprintf(FILE *stream,const char *format,...);
int anisotropic_probe_save_report(const char *directory,char *path,size_t capacity);
#endif
