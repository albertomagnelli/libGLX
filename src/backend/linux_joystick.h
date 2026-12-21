//========================================================================
// GLX 3.6 Linux - www.glx.org
//------------------------------------------------------------------------
// Copyright (c) 2014 Jonas Ådahl <jadahl@gmail.com>
//
// This software is provided 'as-is', without any express or implied
// warranty. In no event will the authors be held liable for any damages
// arising from the use of this software.
//
// Permission is granted to anyone to use this software for any purpose,
// including commercial applications, and to alter it and redistribute it
// freely, subject to the following restrictions:
//
// 1. The origin of this software must not be misrepresented; you must not
//    claim that you wrote the original software. If you use this software
//    in a product, an acknowledgment in the product documentation would
//    be appreciated but is not required.
//
// 2. Altered source versions must be plainly marked as such, and must not
//    be misrepresented as being the original software.
//
// 3. This notice may not be removed or altered from any source
//    distribution.
//
//========================================================================

#include <linux/input.h>
#include <linux/limits.h>
#include <regex.h>

#define GLX_LINUX_JOYSTICK_STATE         _GLXjoystickLinux linjs;
#define GLX_LINUX_LIBRARY_JOYSTICK_STATE _GLXlibraryLinux  linjs;

// Linux-specific joystick data
//
typedef struct _GLXjoystickLinux
{
    int                     fd;
    char                    path[PATH_MAX];
    int                     keyMap[KEY_CNT - BTN_MISC];
    int                     absMap[ABS_CNT];
    struct input_absinfo    absInfo[ABS_CNT];
    int                     hats[4][2];
    // Force Feedback: getrenntes R/W-Handle und hochgeladene Effekt-IDs.
    int                     ffFd;
    int                     ffEffectIds[4];
    unsigned char           ffCaps; // 1=PERIODIC, 2=CONSTANT, 4=SPRING, 8=RUMBLE
} _GLXjoystickLinux;

// Linux-specific joystick API data
//
typedef struct _GLXlibraryLinux
{
    int                     inotify;
    int                     watch;
    regex_t                 regex;
    GLXbool                regexCompiled;
    GLXbool                dropped;
} _GLXlibraryLinux;

void _glxDetectJoystickConnectionLinux(void);

GLXbool _glxInitJoysticksLinux(void);
void _glxTerminateJoysticksLinux(void);
GLXbool _glxPollJoystickLinux(_GLXjoystick* js, int mode);
const char* _glxGetMappingNameLinux(void);
void _glxUpdateGamepadGUIDLinux(char* guid);

