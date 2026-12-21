//========================================================================
// Geprüfte Ganzzahlkonvertierung: strtol statt atoi.
// atoi kann weder ungültige Eingaben noch Overflow melden; strtol meldet
// Fehler über errno und endptr. Alle Helfer geben 0 bei Fehlern zurück.
//========================================================================

#ifndef GLX_PARSE_INT_H
#define GLX_PARSE_INT_H

#include <errno.h>
#include <limits.h>
#include <stdlib.h>

static inline int glxParseLong(const char* text, long* out)
{
    char* end = NULL;
    long value;

    if (!text || !*text || !out)
        return 0;

    errno = 0;
    value = strtol(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0')
        return 0;

    *out = value;
    return 1;
}

static inline int glxParseInt(const char* text, int* out)
{
    long value;
    if (!out || !glxParseLong(text, &value))
        return 0;
    if (value < INT_MIN || value > INT_MAX)
        return 0;

    *out = (int) value;
    return 1;
}

// Betrag einer Ganzzahl ohne abs(INT_MIN)-Overflow.
static inline int glxParseAbsInt(const char* text, int* out)
{
    long value;
    if (!out || !glxParseLong(text, &value))
        return 0;
    if (value == LONG_MIN)
        return 0;
    if (value < 0)
        value = -value;
    if (value > INT_MAX)
        return 0;

    *out = (int) value;
    return 1;
}

#endif // GLX_PARSE_INT_H
