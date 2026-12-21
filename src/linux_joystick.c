//========================================================================
// GLX 3.6 Linux - www.glx.org
//------------------------------------------------------------------------
// Copyright (c) 2002-2006 Marcus Geelnard
// Copyright (c) 2006-2017 Camilla Löwy <elmindreda@glx.org>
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

#include "internal.h"

#if defined(GLX_BUILD_LINUX_JOYSTICK)

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <errno.h>
#include <stdint.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef SYN_DROPPED // < v2.6.39 kernel headers
// Workaround for CentOS-6, which is supported till 2020-11-30, but still on v2.6.32
#define SYN_DROPPED 3
#endif

// Apply an EV_KEY event to the specified joystick
//
static void handleKeyEvent(_GLXjoystick* js, int code, int value)
{
    _glxInputJoystickButton(js,
                             js->linjs.keyMap[code - BTN_MISC],
                             value ? GLX_PRESS : GLX_RELEASE);
}

// Apply an EV_ABS event to the specified joystick
//
static void handleAbsEvent(_GLXjoystick* js, int code, int value)
{
    const int index = js->linjs.absMap[code];

    if (code >= ABS_HAT0X && code <= ABS_HAT3Y)
    {
        static const char stateMap[3][3] =
        {
            { GLX_HAT_CENTERED, GLX_HAT_UP,       GLX_HAT_DOWN },
            { GLX_HAT_LEFT,     GLX_HAT_LEFT_UP,  GLX_HAT_LEFT_DOWN },
            { GLX_HAT_RIGHT,    GLX_HAT_RIGHT_UP, GLX_HAT_RIGHT_DOWN },
        };

        const int hat = (code - ABS_HAT0X) / 2;
        const int axis = (code - ABS_HAT0X) % 2;
        int* state = js->linjs.hats[hat];

        // NOTE: Looking at several input drivers, it seems all hat events use
        //       -1 for left / up, 0 for centered and 1 for right / down
        if (value == 0)
            state[axis] = 0;
        else if (value < 0)
            state[axis] = 1;
        else if (value > 0)
            state[axis] = 2;

        _glxInputJoystickHat(js, index, stateMap[state[0]][state[1]]);
    }
    else
    {
        const struct input_absinfo* info = &js->linjs.absInfo[code];
        float normalized = value;

        const int range = info->maximum - info->minimum;
        if (range)
        {
            // Normalize to 0.0 -> 1.0
            normalized = (normalized - info->minimum) / range;
            // Normalize to -1.0 -> 1.0
            normalized = normalized * 2.0f - 1.0f;
        }

        _glxInputJoystickAxis(js, index, normalized);
    }
}

// Poll state of absolute axes
//
static void pollAbsState(_GLXjoystick* js)
{
    for (int code = 0;  code < ABS_CNT;  code++)
    {
        if (js->linjs.absMap[code] < 0)
            continue;

        struct input_absinfo* info = &js->linjs.absInfo[code];

        if (ioctl(js->linjs.fd, EVIOCGABS(code), info) < 0)
            continue;

        handleAbsEvent(js, code, info->value);
    }
}

#define isBitSet(bit, arr) (arr[(bit) / 8] & (1 << ((bit) % 8)))

// Vorwärtsdeklaration: closeJoystick() liegt vor der FF-Implementierung.
static void ffClose(_GLXjoystick* js);

// Attempt to open the specified joystick device
//
static GLXbool openJoystickDevice(const char* path)
{
    for (int jid = 0;  jid <= GLX_JOYSTICK_LAST;  jid++)
    {
        if (!_glx.joysticks[jid].connected)
            continue;
        if (strcmp(_glx.joysticks[jid].linjs.path, path) == 0)
            return GLX_FALSE;
    }

    _GLXjoystickLinux linjs = {0};
    linjs.ffFd = -1;
    linjs.fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (linjs.fd == -1)
        return GLX_FALSE;

    char evBits[(EV_CNT + 7) / 8] = {0};
    char keyBits[(KEY_CNT + 7) / 8] = {0};
    char absBits[(ABS_CNT + 7) / 8] = {0};
    struct input_id id;

    if (ioctl(linjs.fd, EVIOCGBIT(0, sizeof(evBits)), evBits) < 0 ||
        ioctl(linjs.fd, EVIOCGBIT(EV_KEY, sizeof(keyBits)), keyBits) < 0 ||
        ioctl(linjs.fd, EVIOCGBIT(EV_ABS, sizeof(absBits)), absBits) < 0 ||
        ioctl(linjs.fd, EVIOCGID, &id) < 0)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Linux: Failed to query input device: %s",
                        strerror(errno));
        close(linjs.fd);
        return GLX_FALSE;
    }

    // Ensure this device supports the events expected of a joystick
    if (!isBitSet(EV_ABS, evBits))
    {
        close(linjs.fd);
        return GLX_FALSE;
    }

    char name[256] = "";

    if (ioctl(linjs.fd, EVIOCGNAME(sizeof(name)), name) < 0)
        strncpy(name, "Unknown", sizeof(name));

    char guid[33] = "";

    // Generate a joystick GUID that matches the SDL 2.0.5+ one.
    // Die Feldreihenfolge kommt aus der gemeinsamen Gamepad-Datenbank.
    if (id.vendor && id.product && id.version)
    {
        glxGamepadMakeGuid(id.bustype, id.vendor, id.product, id.version, guid);
    }
    else
    {
        sprintf(guid, "%02x%02x0000%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x00",
                id.bustype & 0xff, id.bustype >> 8,
                name[0], name[1], name[2], name[3],
                name[4], name[5], name[6], name[7],
                name[8], name[9], name[10]);
    }

    int axisCount = 0, buttonCount = 0, hatCount = 0;

    for (int code = BTN_MISC;  code < KEY_CNT;  code++)
    {
        if (!isBitSet(code, keyBits))
            continue;

        linjs.keyMap[code - BTN_MISC] = buttonCount;
        buttonCount++;
    }

    for (int code = 0;  code < ABS_CNT;  code++)
    {
        linjs.absMap[code] = -1;
        if (!isBitSet(code, absBits))
            continue;

        if (code >= ABS_HAT0X && code <= ABS_HAT3Y)
        {
            linjs.absMap[code] = hatCount;
            hatCount++;
            // Skip the Y axis
            code++;
        }
        else
        {
            if (ioctl(linjs.fd, EVIOCGABS(code), &linjs.absInfo[code]) < 0)
                continue;

            linjs.absMap[code] = axisCount;
            axisCount++;
        }
    }

    _GLXjoystick* js =
        _glxAllocJoystick(name, guid, axisCount, buttonCount, hatCount);
    if (!js)
    {
        close(linjs.fd);
        return GLX_FALSE;
    }

    strncpy(linjs.path, path, sizeof(linjs.path) - 1);
    memcpy(&js->linjs, &linjs, sizeof(linjs));

    pollAbsState(js);

    _glxInputJoystick(js, GLX_CONNECTED);
    return GLX_TRUE;
}

#undef isBitSet

// Frees all resources associated with the specified joystick
//
static void closeJoystick(_GLXjoystick* js)
{
    _glxInputJoystick(js, GLX_DISCONNECTED);
    ffClose(js);
    close(js->linjs.fd);
    _glxFreeJoystick(js);
}

// Lexically compare joysticks by name; used by qsort
//
static int compareJoysticks(const void* fp, const void* sp)
{
    const _GLXjoystick* fj = fp;
    const _GLXjoystick* sj = sp;
    return strcmp(fj->linjs.path, sj->linjs.path);
}


//////////////////////////////////////////////////////////////////////////
//////                       GLX internal API                      //////
//////////////////////////////////////////////////////////////////////////

void _glxDetectJoystickConnectionLinux(void)
{
    if (_glx.linjs.inotify <= 0)
        return;

    ssize_t offset = 0;
    char buffer[16384];
    const ssize_t size = read(_glx.linjs.inotify, buffer, sizeof(buffer));

    while (size > offset)
    {
        regmatch_t match;
        const struct inotify_event* e = (struct inotify_event*) (buffer + offset);

        offset += sizeof(struct inotify_event) + e->len;

        if (regexec(&_glx.linjs.regex, e->name, 1, &match, 0) != 0)
            continue;

        char path[PATH_MAX];
        snprintf(path, sizeof(path), "/dev/input/%s", e->name);

        if (e->mask & (IN_CREATE | IN_ATTRIB))
            openJoystickDevice(path);
        else if (e->mask & IN_DELETE)
        {
            for (int jid = 0;  jid <= GLX_JOYSTICK_LAST;  jid++)
            {
                if (strcmp(_glx.joysticks[jid].linjs.path, path) == 0)
                {
                    closeJoystick(_glx.joysticks + jid);
                    break;
                }
            }
        }
    }
}


// Stoppt und entfernt alle hochgeladenen Effekte des Joysticks.
//
static void ffStopEffects(_GLXjoystick* js)
{
    const int fd = js->linjs.ffFd;
    if (fd < 0)
        return;

    for (int i = 0;  i < 4;  i++)
    {
        const int id = js->linjs.ffEffectIds[i];
        if (id < 0)
            continue;

        struct input_event event;
        memset(&event, 0, sizeof(event));
        event.type = EV_FF;
        event.code = (unsigned short) id;
        event.value = 0;
        if (write(fd, &event, sizeof(event)) != (ssize_t) sizeof(event))
        {
            // Ein nicht mehr angeschlossenes Gerät darf hier nicht hängen.
        }
        ioctl(fd, EVIOCRMFF, id);
        js->linjs.ffEffectIds[i] = -1;
    }
}

// Lädt einen evdev-Effekt hoch und merkt sich die ID im angegebenen Steckplatz.
//
static GLXbool ffUpload(_GLXjoystick* js, int slot, int type,
                        float strength, float secondary,
                        int periodMs, double seconds)
{
    const int fd = js->linjs.ffFd;
    if (fd < 0 || slot < 0 || slot >= 4)
        return GLX_FALSE;

    struct ff_effect effect;
    memset(&effect, 0, sizeof(effect));
    effect.type = (unsigned short) type;
    effect.id = -1;
    effect.replay.delay = 0;
    effect.replay.length = (unsigned short) (seconds * 1000.0);

    if (type == FF_PERIODIC)
    {
        effect.u.periodic.waveform = FF_SINE;
        effect.u.periodic.period = (unsigned short) (periodMs ? periodMs : 20);
        effect.u.periodic.magnitude = (short) (strength * 32767.f);
        effect.u.periodic.offset = 0;
    }
    else if (type == FF_CONSTANT)
    {
        effect.u.constant.level = (short) (strength * 32767.f);
    }
    else if (type == FF_SPRING)
    {
        for (int axis = 0;  axis < 2;  axis++)
        {
            effect.u.condition[axis].left_saturation  = (unsigned short) (strength * 32767.f);
            effect.u.condition[axis].right_saturation = (unsigned short) (strength * 32767.f);
            effect.u.condition[axis].left_coeff = (short) (strength * 100.f);
            effect.u.condition[axis].right_coeff = (short) (strength * 100.f);
        }
    }
    else if (type == FF_RUMBLE)
    {
        effect.u.rumble.strong_magnitude = (unsigned short) (strength * 65535.f);
        effect.u.rumble.weak_magnitude = (unsigned short) (secondary * 65535.f);
    }
    else
    {
        return GLX_FALSE;
    }

    if (ioctl(fd, EVIOCSFF, &effect) < 0)
        return GLX_FALSE;

    js->linjs.ffEffectIds[slot] = effect.id;
    return GLX_TRUE;
}

// Startet einen hochgeladenen Effekt; der Kernel stoppt ihn nach replay.length.
//
static GLXbool ffPlay(_GLXjoystick* js, int slot)
{
    const int fd = js->linjs.ffFd;
    const int id = js->linjs.ffEffectIds[slot];
    if (fd < 0 || slot < 0 || slot >= 4 || id < 0)
        return GLX_FALSE;

    struct input_event event;
    memset(&event, 0, sizeof(event));
    event.type = EV_FF;
    event.code = (unsigned short) id;
    event.value = 1;
    return write(fd, &event, sizeof(event)) == (ssize_t) sizeof(event);
}

// Öffnet das evdev-Gerät schreibend und erfragt die unterstützten Effekte.
//
static GLXbool ffOpen(_GLXjoystick* js)
{
    if (js->linjs.ffFd >= 0)
        return GLX_TRUE;

    const int fd = open(js->linjs.path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return GLX_FALSE;

    unsigned char bits[32] = {0};
    if (ioctl(fd, EVIOCGBIT(EV_FF, sizeof(bits)), bits) < 0)
    {
        close(fd);
        return GLX_FALSE;
    }

    unsigned char caps = 0;
    if (bits[FF_PERIODIC / 8] & (1u << (FF_PERIODIC % 8)))
        caps |= 1;
    if (bits[FF_CONSTANT / 8] & (1u << (FF_CONSTANT % 8)))
        caps |= 2;
    if (bits[FF_SPRING / 8] & (1u << (FF_SPRING % 8)))
        caps |= 4;
    if (bits[FF_RUMBLE / 8] & (1u << (FF_RUMBLE % 8)))
        caps |= 8;

    if (!caps)
    {
        close(fd);
        return GLX_FALSE;
    }

    js->linjs.ffFd = fd;
    js->linjs.ffCaps = caps;
    return GLX_TRUE;
}

static GLXbool ffHasForceFeedback(_GLXjoystick* js)
{
    return ffOpen(js);
}

// Zwei periodische Sinuseffekte (niedrig/hoch) oder, wenn der Treiber nur
// FF_RUMBLE kennt, ein gemischter Rumble-Effekt.
//
static GLXbool ffRumble(_GLXjoystick* js, float low, float high, double seconds)
{
    if (!ffOpen(js))
        return GLX_FALSE;

    ffStopEffects(js);

    if (js->linjs.ffCaps & 1)
    {
        if (!ffUpload(js, 0, FF_PERIODIC, low, 0.f, 20, seconds))
            return GLX_FALSE;
        if (!ffUpload(js, 1, FF_PERIODIC, high, 0.f, 4, seconds))
            return GLX_FALSE;
        return ffPlay(js, 0) && ffPlay(js, 1);
    }

    if (js->linjs.ffCaps & 8)
    {
        if (!ffUpload(js, 0, FF_RUMBLE, low, high, 0, seconds))
            return GLX_FALSE;
        return ffPlay(js, 0);
    }

    return GLX_FALSE;
}

static GLXbool ffPlayEffect(_GLXjoystick* js, int effect,
                            float strength, double seconds)
{
    if (!ffOpen(js))
        return GLX_FALSE;

    ffStopEffects(js);

    int type = -1;
    unsigned char required = 0;
    if (effect == GLX_EFFECT_RUMBLE)
    {
        type = (js->linjs.ffCaps & 1) ? FF_PERIODIC : FF_RUMBLE;
        required = (js->linjs.ffCaps & 1) ? 1 : 8;
    }
    else if (effect == GLX_EFFECT_CONSTANT)
    {
        type = FF_CONSTANT;
        required = 2;
    }
    else if (effect == GLX_EFFECT_PERIODIC)
    {
        type = FF_PERIODIC;
        required = 1;
    }
    else if (effect == GLX_EFFECT_SPRING)
    {
        type = FF_SPRING;
        required = 4;
    }

    if (type < 0 || !(js->linjs.ffCaps & required))
        return GLX_FALSE;
    if (!ffUpload(js, 0, type, strength, strength, 0, seconds))
        return GLX_FALSE;
    return ffPlay(js, 0);
}

static GLXbool ffStop(_GLXjoystick* js)
{
    ffStopEffects(js);
    return GLX_TRUE;
}

static void ffClose(_GLXjoystick* js)
{
    ffStopEffects(js);
    if (js->linjs.ffFd >= 0)
    {
        close(js->linjs.ffFd);
        js->linjs.ffFd = -1;
    }
    js->linjs.ffCaps = 0;
}

GLXbool _glxInitJoysticksLinux(void)
{
    const char* dirname = "/dev/input";

    _glx.platform.hasForceFeedback = ffHasForceFeedback;
    _glx.platform.playRumble = ffRumble;
    _glx.platform.playEffect = ffPlayEffect;
    _glx.platform.stopEffects = ffStop;
    _glx.platform.closeForceFeedback = ffClose;

    _glx.linjs.inotify = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (_glx.linjs.inotify > 0)
    {
        // HACK: Register for IN_ATTRIB to get notified when udev is done
        //       This works well in practice but the true way is libudev

        _glx.linjs.watch = inotify_add_watch(_glx.linjs.inotify,
                                              dirname,
                                              IN_CREATE | IN_ATTRIB | IN_DELETE);
    }

    // Continue without device connection notifications if inotify fails

    _glx.linjs.regexCompiled = (regcomp(&_glx.linjs.regex, "^event[0-9]\\+$", 0) == 0);
    if (!_glx.linjs.regexCompiled)
    {
        _glxInputError(GLX_PLATFORM_ERROR, "Linux: Failed to compile regex");
        return GLX_FALSE;
    }

    int count = 0;

    DIR* dir = opendir(dirname);
    if (dir)
    {
        struct dirent* entry;

        while ((entry = readdir(dir)))
        {
            regmatch_t match;

            if (regexec(&_glx.linjs.regex, entry->d_name, 1, &match, 0) != 0)
                continue;

            char path[PATH_MAX];

            snprintf(path, sizeof(path), "%s/%s", dirname, entry->d_name);

            if (openJoystickDevice(path))
                count++;
        }

        closedir(dir);
    }

    // Continue with no joysticks if enumeration fails

    qsort(_glx.joysticks, count, sizeof(_GLXjoystick), compareJoysticks);
    return GLX_TRUE;
}

void _glxTerminateJoysticksLinux(void)
{
    for (int jid = 0;  jid <= GLX_JOYSTICK_LAST;  jid++)
    {
        _GLXjoystick* js = _glx.joysticks + jid;
        if (js->connected)
            closeJoystick(js);
    }

    if (_glx.linjs.inotify > 0)
    {
        if (_glx.linjs.watch > 0)
            inotify_rm_watch(_glx.linjs.inotify, _glx.linjs.watch);

        close(_glx.linjs.inotify);
    }

    if (_glx.linjs.regexCompiled)
        regfree(&_glx.linjs.regex);
}

GLXbool _glxPollJoystickLinux(_GLXjoystick* js, int mode)
{
    // Read all queued events (non-blocking)
    for (;;)
    {
        struct input_event e;

        errno = 0;
        if (read(js->linjs.fd, &e, sizeof(e)) < 0)
        {
            // Reset the joystick slot if the device was disconnected
            if (errno == ENODEV)
                closeJoystick(js);

            break;
        }

        if (e.type == EV_SYN)
        {
            if (e.code == SYN_DROPPED)
                _glx.linjs.dropped = GLX_TRUE;
            else if (e.code == SYN_REPORT)
            {
                _glx.linjs.dropped = GLX_FALSE;
                pollAbsState(js);
            }
        }

        if (_glx.linjs.dropped)
            continue;

        if (e.type == EV_KEY)
            handleKeyEvent(js, e.code, e.value);
        else if (e.type == EV_ABS)
            handleAbsEvent(js, e.code, e.value);
    }

    return js->connected;
}

const char* _glxGetMappingNameLinux(void)
{
    return "Linux";
}

void _glxUpdateGamepadGUIDLinux(char* guid)
{
}

#endif // GLX_BUILD_LINUX_JOYSTICK

