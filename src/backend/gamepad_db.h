#pragma once
//
// Interne C-Brücke zur C++-Gamepad-Datenbank (nur für GLX-Bausteine).
//
#include "../../include/GLX/backend/glx.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

//Erzeugt eine komplette SDL-Mapping-Zeile für Eintrag `index`, sofern die
//Plattform passt. Rückgabe: 1 = Zeile geschrieben, 0 = Eintrag übersprungen.
int _glxGamepadDatabaseMappingLine(int index, const char* platform,
                                   char* buffer, size_t size);

#ifdef __cplusplus
}
#endif
