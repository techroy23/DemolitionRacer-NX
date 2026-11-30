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

/* Unsupported legacy experiment keys are diagnostic-only. Values are sanitized
 * to a fixed vocabulary and never activate a renderer feature. */
static const char *const unsupported_keys[] = {"ANISOTROPIC_FILTER", "MSAA", "TESSELLATION"};
static const char *const unsupported_values[] = {"absent", "OFF", "x2", "x4", "x8", "x16", "x32", "unrecognized", "malformed", "duplicate"};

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
