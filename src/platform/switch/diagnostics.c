#include "diagnostics.h"
#include <ctype.h>
#include <string.h>

static char *skip_spaces(char *cursor)
{
    while (*cursor && isspace((unsigned char)*cursor))
        ++cursor;
    return cursor;
}

const char *diagnostics_level_name(DiagnosticLevel level)
{
    switch (level)
    {
        case DIAGNOSTICS_OFF: return "false";
        case DIAGNOSTICS_FATAL: return "FATAL";
        case DIAGNOSTICS_ERROR: return "ERROR";
        case DIAGNOSTICS_WARN: return "WARN";
        case DIAGNOSTICS_INFO: return "INFO";
        case DIAGNOSTICS_DEBUG: return "DEBUG";
        case DIAGNOSTICS_TRACE: return "TRACE";
        default: return "INVALID";
    }
}

/* Sanitized legacy request vocabulary: AF is optional base-only runtime policy;
 * MSAA/TESSELLATION remain diagnostic-only and ignored. */
static const char *const unsupported_keys[] = {"ANISOTROPIC_FILTER", "MSAA", "TESSELLATION"};
static const char *const unsupported_values[] = {"absent", "OFF", "x2", "x4", "x8", "x16", "x32", "unrecognized", "malformed", "duplicate", "x1"};
unsigned diagnostics_track_af_request(const DiagnosticSettings *settings) {
    unsigned code=settings?settings->unsupported_requests[0]:0;
    if(code==10u)return 1u; /* Base-linear control, not an anisotropic effect claim. */
    return code>=2u && code<=6u ? 1u<<(code-1u) : 0u;
}

bool diagnostics_setting_line(const DiagnosticSettings *c, unsigned index, char *line, size_t capacity)
{
    const char *keys[] = {"LOG", "FPS_OVERLAY", "UPSCALE", "DISPLAY_FILTER", "DISPLAY_WORKER", "CAR_LOD", "TRACK_DISTANCE"};
    const char *value;
    char scale[16];
    int written;
    if (index >= 10) return false;
    if (index >= 7) {
        unsigned code=c->unsupported_requests[index-7];
        if (!code) return false;
        if (code>=sizeof unsupported_values/sizeof *unsupported_values) code=7;
        if(index==7) {
            written=snprintf(line,capacity,"ANISOTROPIC_FILTER: requested=%s runtime=%s",
                unsupported_values[code],((code>=2 && code<=6) || code==10)?
                "pending-context; base-only; applied coverage unmeasured":"OFF");
            return written>=0 && (size_t)written<capacity;
        }
        written=snprintf(line,capacity,"%s: requested=%s effective=OFF unsupported; ignored",
                         unsupported_keys[index-7],unsupported_values[code]);
    } else {
        switch(index) {
            case 0: value=diagnostics_level_name(c->level); break;
            case 1: value=c->fps_overlay?"true":"false"; break;
            case 2:
                if (c->upscale) snprintf(scale,sizeof scale,"x%u",c->upscale);
                else snprintf(scale,sizeof scale,"FIT");
                value=scale; break;
            case 3: value=c->display_filter==FRAMEBUFFER_FILTER_BILINEAR?"BILINEAR":"NEAREST"; break;
            case 4: value=c->display_worker?"true":"false"; break;
            case 5: value=c->car_lod_extended?"EXTENDED":"STOCK"; break;
            default: value=c->track_distance_extended?"EXTENDED":"STOCK"; break;
        }
        written=snprintf(line,capacity,"%s: %s",keys[index],value);
    }
    return written>=0 && (size_t)written<capacity;
}

static bool parse_unsupported(char *key, DiagnosticSettings *c)
{
    for (unsigned i=0;i<3;++i) {
        size_t length=strlen(unsupported_keys[i]);
        if (strncmp(key,unsupported_keys[i],length) ||
            (key[length] && key[length]!=':' && !isspace((unsigned char)key[length]))) continue;
        if (c->unsupported_requests[i]) { c->unsupported_requests[i]=9; return true; }
        char *separator=skip_spaces(key+length);
        c->unsupported_requests[i]=8;
        if (*separator!=':' || !isspace((unsigned char)separator[1])) return true;
        char *value=skip_spaces(separator+1);
        char quote=(*value=='\'' || *value=='"')?*value++:0;
        char *end=value;
        while (*end && (quote?*end!=quote:!isspace((unsigned char)*end))) ++end;
        if (quote && *end!=quote) return true;
        char *tail=end+(quote!=0);
        if (*tail && !isspace((unsigned char)*tail)) return true;
        tail=skip_spaces(tail);
        if (*tail && *tail!='#') return true;
        *end=0;
        c->unsupported_requests[i]=7;
        for (unsigned code=1;code<=6;++code)
            if (!strcmp(value,unsupported_values[code])) c->unsupported_requests[i]=code;
        if(i==0 && !strcmp(value,"x1"))c->unsupported_requests[i]=10;
        return true;
    }
    return false;
}

bool diagnostics_parse_settings(FILE *settings, DiagnosticSettings *configuration)
{
    *configuration = (DiagnosticSettings){.level = DIAGNOSTICS_INFO, .display_filter = FRAMEBUFFER_FILTER_NEAREST};
    DiagnosticSettings parsed = *configuration;
    if (!settings)
        return true;
    const char *keys[] = {"LOG", "FPS_OVERLAY", "UPSCALE", "DISPLAY_FILTER", "DISPLAY_WORKER", "CAR_LOD", "TRACK_DISTANCE"};
    unsigned defined = 0;
    bool first_line = true;
    char line[256];
    while (fgets(line, sizeof(line), settings))
    {
        if (!strchr(line, '\n') && !feof(settings))
            return false;
        char *key = line;
        if (first_line && strncmp(key, "\xef\xbb\xbf", 3) == 0)
            key += 3;
        first_line = false;
        if (parse_unsupported(key, &parsed)) continue;
        unsigned field;
        for (field = 0; field < sizeof(keys) / sizeof(*keys); ++field)
        {
            size_t length = strlen(keys[field]);
            if (strncmp(key, keys[field], length) == 0 &&
                (key[length] == ':' || !key[length] || isspace((unsigned char)key[length])))
                break;
        }
        if (field == sizeof(keys) / sizeof(*keys))
            continue;
        char *separator = skip_spaces(key + strlen(keys[field]));
        if (*separator != ':' || !isspace((unsigned char)separator[1]) || (defined & (1u << field)))
            return false;
        char *value = skip_spaces(separator + 1);
        char quote = (*value == '\'' || *value == '"') ? *value++ : '\0';
        char *end = value;
        while (*end && (quote ? *end != quote : !isspace((unsigned char)*end)))
            ++end;
        if (quote && *end != quote)
            return false;
        char *tail = end + (quote != '\0');
        if (*tail && !isspace((unsigned char)*tail))
            return false;
        tail = skip_spaces(tail);
        if (*tail && *tail != '#')
            return false;
        *end = '\0';
        switch (field)
        {
            case 0:
                for (parsed.level = DIAGNOSTICS_OFF; parsed.level <= DIAGNOSTICS_TRACE; ++parsed.level)
                    if (!strcmp(value, diagnostics_level_name(parsed.level)))
                        break;
                if (parsed.level > DIAGNOSTICS_TRACE)
                    return false;
                /* An explicit no-file request remains safe if a later field is bad. */
                if (parsed.level == DIAGNOSTICS_OFF) configuration->level = DIAGNOSTICS_OFF;
                break;
            case 1:
                if (!strcmp(value, "true")) parsed.fps_overlay = true;
                else if (strcmp(value, "false")) return false;
                break;
            case 2:
                if (!strcmp(value, "FIT")) break;
                if (strlen(value) != 2 || value[0] != 'x' || value[1] < '2' || value[1] > '4') return false;
                parsed.upscale = (unsigned)(value[1] - '0');
                break;
            case 3:
                if (!strcmp(value, "BILINEAR")) parsed.display_filter = FRAMEBUFFER_FILTER_BILINEAR;
                else if (strcmp(value, "NEAREST")) return false;
                break;
            case 4:
                if (!strcmp(value, "true")) parsed.display_worker = true;
                else if (strcmp(value, "false")) return false;
                break;
            case 5:
            case 6:
                if (!strcmp(value, "EXTENDED"))
                {
                    if (field == 5) parsed.car_lod_extended = true;
                    else parsed.track_distance_extended = true;
                }
                else if (strcmp(value, "STOCK")) return false;
                break;
        }
        defined |= 1u << field;
    }
    if (ferror(settings))
        return false;
    *configuration = parsed;
    return true;
}

DiagnosticLevel diagnostics_read_settings(FILE *settings)
{
    DiagnosticSettings configuration;
    return diagnostics_parse_settings(settings, &configuration) ? configuration.level : DIAGNOSTICS_INVALID;
}

bool diagnostics_vwrite(FILE *log, DiagnosticLevel threshold, DiagnosticLevel level,
                        const char *format, va_list arguments)
{
    if (level > threshold)
        return true;
    return log && fprintf(log, "[%s] ", diagnostics_level_name(level)) >= 0 &&
           vfprintf(log, format, arguments) >= 0 && fputc('\n', log) != EOF && fflush(log) == 0;
}

bool diagnostics_write(FILE *log, DiagnosticLevel threshold, DiagnosticLevel level,
                       const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    bool written = diagnostics_vwrite(log, threshold, level, format, arguments);
    va_end(arguments);
    return written;
}

bool diagnostics_batch_begin(DiagnosticBatch *batch, FILE *log)
{
    if (!batch || !log || batch->log) return false; /* nesting refused */
    batch->log = log;
    batch->used = 0;
    return true;
}

void diagnostics_batch_cancel(DiagnosticBatch *batch)
{
    if (batch) { batch->log = NULL; batch->used = 0; }
}

static bool diagnostics_batch_flush(DiagnosticBatch *batch)
{
    if (!batch->used) return true;
    const size_t used = batch->used;
    batch->used = 0; /* no retries/duplicate prefix after partial writes */
    if (fwrite(batch->bytes, 1, used, batch->log) == used && fflush(batch->log) == 0)
        return true;
    diagnostics_batch_cancel(batch);
    return false;
}

bool diagnostics_batch_end(DiagnosticBatch *batch)
{
    if (!batch) return false;
    const bool ok = !batch->log || diagnostics_batch_flush(batch);
    diagnostics_batch_cancel(batch);
    return ok;
}

bool diagnostics_batch_vwrite(DiagnosticBatch *batch, FILE *log, DiagnosticLevel threshold,
    DiagnosticLevel level, uint64_t timestamp_us, const char *format, va_list arguments)
{
    if (level > threshold || threshold == DIAGNOSTICS_OFF) return true;
    if (!log || !batch || (batch->log && batch->log != log)) return false;
    if (batch->log && level > DIAGNOSTICS_ERROR) {
        /* At most two bounded formatting attempts; oversized lines stream through
         * the original writer after draining, never truncate or allocate text. */
        for (unsigned attempt = 0; attempt < 2; ++attempt) {
            const size_t available = sizeof batch->bytes - batch->used;
            char *out = batch->bytes + batch->used;
            int prefix = snprintf(out, available, "[%10llu ms] [%s] ",
                (unsigned long long)(timestamp_us / 1000), diagnostics_level_name(level));
            if (prefix < 0) { diagnostics_batch_cancel(batch); return false; }
            if ((size_t)prefix < available) {
                va_list copy;
                va_copy(copy, arguments);
                const int n = vsnprintf(out + prefix, available - (size_t)prefix, format, copy);
                va_end(copy);
                if (n < 0) { diagnostics_batch_cancel(batch); return false; }
                if ((size_t)n < available - (size_t)prefix) {
                    batch->used += (size_t)prefix + (size_t)n;
                    batch->bytes[batch->used++] = '\n';
                    return true;
                }
            }
            if (!diagnostics_batch_flush(batch)) return false;
        }
    }
    /* Errors/fatals are still immediate and ordered before the caller's fsync. */
    if (batch->log && !diagnostics_batch_flush(batch)) return false;
    return fprintf(log, "[%10llu ms] ", (unsigned long long)(timestamp_us / 1000)) >= 0 &&
        diagnostics_vwrite(log, threshold, level, format, arguments);
}

bool diagnostics_batch_write(DiagnosticBatch *batch, FILE *log, DiagnosticLevel threshold,
    DiagnosticLevel level, uint64_t timestamp_us, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    const bool ok = diagnostics_batch_vwrite(batch, log, threshold, level, timestamp_us, format, arguments);
    va_end(arguments);
    return ok;
}
