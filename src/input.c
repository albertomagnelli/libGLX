//========================================================================
// GLX 3.6 - www.glx.org
//------------------------------------------------------------------------
// Copyright (c) 2002-2006 Marcus Geelnard
// Copyright (c) 2006-2019 Camilla Löwy <elmindreda@glx.org>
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
#include "gamepad_db.h"
#include "mappings.h"

#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

// Internal key state used for sticky keys
#define _GLX_STICK 3

// Internal constants for gamepad mapping source types
#define _GLX_JOYSTICK_AXIS     1
#define _GLX_JOYSTICK_BUTTON   2
#define _GLX_JOYSTICK_HATBIT   3

#define GLX_MOD_MASK (GLX_MOD_SHIFT | \
                       GLX_MOD_CONTROL | \
                       GLX_MOD_ALT | \
                       GLX_MOD_SUPER | \
                       GLX_MOD_CAPS_LOCK | \
                       GLX_MOD_NUM_LOCK)

// Initializes the platform joystick API if it has not been already
//
static GLXbool initJoysticks(void)
{
    if (!_glx.joysticksInitialized)
    {
        if (!_glx.platform.initJoysticks())
        {
            _glx.platform.terminateJoysticks();
            return GLX_FALSE;
        }
    }

    return _glx.joysticksInitialized = GLX_TRUE;
}

// Finds a mapping based on joystick GUID
//
static _GLXmapping* findMapping(const char* guid)
{
    int i;

    for (i = 0;  i < _glx.mappingCount;  i++)
    {
        if (strcmp(_glx.mappings[i].guid, guid) == 0)
            return _glx.mappings + i;
    }

    return NULL;
}

// Checks whether a gamepad mapping element is present in the hardware
//
static GLXbool isValidElementForJoystick(const _GLXmapelement* e,
                                          const _GLXjoystick* js)
{
    if (e->type == _GLX_JOYSTICK_HATBIT && (e->index >> 4) >= js->hatCount)
        return GLX_FALSE;
    else if (e->type == _GLX_JOYSTICK_BUTTON && e->index >= js->buttonCount)
        return GLX_FALSE;
    else if (e->type == _GLX_JOYSTICK_AXIS && e->index >= js->axisCount)
        return GLX_FALSE;

    return GLX_TRUE;
}

// Finds a mapping based on joystick GUID and verifies element indices
//
static _GLXmapping* findValidMapping(const _GLXjoystick* js)
{
    _GLXmapping* mapping = findMapping(js->guid);
    if (mapping)
    {
        int i;

        for (i = 0;  i <= GLX_GAMEPAD_BUTTON_LAST;  i++)
        {
            if (!isValidElementForJoystick(mapping->buttons + i, js))
                return NULL;
        }

        for (i = 0;  i <= GLX_GAMEPAD_AXIS_LAST;  i++)
        {
            if (!isValidElementForJoystick(mapping->axes + i, js))
                return NULL;
        }
    }

    return mapping;
}

// Parses an SDL_GameControllerDB line and adds it to the mapping list
//
static GLXbool parseMapping(_GLXmapping* mapping, const char* string)
{
    const char* c = string;
    size_t i, length;
    struct
    {
        const char* name;
        _GLXmapelement* element;
    } fields[] =
    {
        { "platform",      NULL },
        { "a",             mapping->buttons + GLX_GAMEPAD_BUTTON_A },
        { "b",             mapping->buttons + GLX_GAMEPAD_BUTTON_B },
        { "x",             mapping->buttons + GLX_GAMEPAD_BUTTON_X },
        { "y",             mapping->buttons + GLX_GAMEPAD_BUTTON_Y },
        { "back",          mapping->buttons + GLX_GAMEPAD_BUTTON_BACK },
        { "start",         mapping->buttons + GLX_GAMEPAD_BUTTON_START },
        { "guide",         mapping->buttons + GLX_GAMEPAD_BUTTON_GUIDE },
        { "leftshoulder",  mapping->buttons + GLX_GAMEPAD_BUTTON_LEFT_BUMPER },
        { "rightshoulder", mapping->buttons + GLX_GAMEPAD_BUTTON_RIGHT_BUMPER },
        { "leftstick",     mapping->buttons + GLX_GAMEPAD_BUTTON_LEFT_THUMB },
        { "rightstick",    mapping->buttons + GLX_GAMEPAD_BUTTON_RIGHT_THUMB },
        { "dpup",          mapping->buttons + GLX_GAMEPAD_BUTTON_DPAD_UP },
        { "dpright",       mapping->buttons + GLX_GAMEPAD_BUTTON_DPAD_RIGHT },
        { "dpdown",        mapping->buttons + GLX_GAMEPAD_BUTTON_DPAD_DOWN },
        { "dpleft",        mapping->buttons + GLX_GAMEPAD_BUTTON_DPAD_LEFT },
        { "lefttrigger",   mapping->axes + GLX_GAMEPAD_AXIS_LEFT_TRIGGER },
        { "righttrigger",  mapping->axes + GLX_GAMEPAD_AXIS_RIGHT_TRIGGER },
        { "leftx",         mapping->axes + GLX_GAMEPAD_AXIS_LEFT_X },
        { "lefty",         mapping->axes + GLX_GAMEPAD_AXIS_LEFT_Y },
        { "rightx",        mapping->axes + GLX_GAMEPAD_AXIS_RIGHT_X },
        { "righty",        mapping->axes + GLX_GAMEPAD_AXIS_RIGHT_Y }
    };

    length = strcspn(c, ",");
    if (length != 32 || c[length] != ',')
    {
        _glxInputError(GLX_INVALID_VALUE, NULL);
        return GLX_FALSE;
    }

    memcpy(mapping->guid, c, length);
    c += length + 1;

    length = strcspn(c, ",");
    if (length >= sizeof(mapping->name) || c[length] != ',')
    {
        _glxInputError(GLX_INVALID_VALUE, NULL);
        return GLX_FALSE;
    }

    memcpy(mapping->name, c, length);
    c += length + 1;

    while (*c)
    {
        // TODO: Implement output modifiers
        if (*c == '+' || *c == '-')
            return GLX_FALSE;

        for (i = 0;  i < sizeof(fields) / sizeof(fields[0]);  i++)
        {
            length = strlen(fields[i].name);
            if (strncmp(c, fields[i].name, length) != 0 || c[length] != ':')
                continue;

            c += length + 1;

            if (fields[i].element)
            {
                _GLXmapelement* e = fields[i].element;
                int8_t minimum = -1;
                int8_t maximum = 1;

                if (*c == '+')
                {
                    minimum = 0;
                    c += 1;
                }
                else if (*c == '-')
                {
                    maximum = 0;
                    c += 1;
                }

                if (*c == 'a')
                    e->type = _GLX_JOYSTICK_AXIS;
                else if (*c == 'b')
                    e->type = _GLX_JOYSTICK_BUTTON;
                else if (*c == 'h')
                    e->type = _GLX_JOYSTICK_HATBIT;
                else
                    break;

                if (e->type == _GLX_JOYSTICK_HATBIT)
                {
                    const unsigned long hat = strtoul(c + 1, (char**) &c, 10);
                    const unsigned long bit = strtoul(c + 1, (char**) &c, 10);
                    e->index = (uint8_t) ((hat << 4) | bit);
                }
                else
                    e->index = (uint8_t) strtoul(c + 1, (char**) &c, 10);

                if (e->type == _GLX_JOYSTICK_AXIS)
                {
                    e->axisScale = 2 / (maximum - minimum);
                    e->axisOffset = -(maximum + minimum);

                    if (*c == '~')
                    {
                        e->axisScale = -e->axisScale;
                        e->axisOffset = -e->axisOffset;
                    }
                }
            }
            else
            {
                const char* name = _glx.platform.getMappingName();
                length = strlen(name);
                if (strncmp(c, name, length) != 0)
                    return GLX_FALSE;
            }

            break;
        }

        c += strcspn(c, ",");
        c += strspn(c, ",");
    }

    for (i = 0;  i < 32;  i++)
    {
        if (mapping->guid[i] >= 'A' && mapping->guid[i] <= 'F')
            mapping->guid[i] += 'a' - 'A';
    }

    _glx.platform.updateGamepadGUID(mapping->guid);
    return GLX_TRUE;
}


//////////////////////////////////////////////////////////////////////////
//////                         GLX event API                       //////
//////////////////////////////////////////////////////////////////////////

// Notifies shared code of a physical key event
//
void _glxInputKey(_GLXwindow* window, int key, int scancode, int action, int mods)
{
    assert(window != NULL);
    assert(key >= 0 || key == GLX_KEY_UNKNOWN);
    assert(key <= GLX_KEY_LAST);
    assert(action == GLX_PRESS || action == GLX_RELEASE);
    assert(mods == (mods & GLX_MOD_MASK));

    if (key >= 0 && key <= GLX_KEY_LAST)
    {
        GLXbool repeated = GLX_FALSE;

        if (action == GLX_RELEASE && window->keys[key] == GLX_RELEASE)
            return;

        if (action == GLX_PRESS && window->keys[key] == GLX_PRESS)
            repeated = GLX_TRUE;

        if (action == GLX_RELEASE && window->stickyKeys)
            window->keys[key] = _GLX_STICK;
        else
            window->keys[key] = (char) action;

        if (repeated)
            action = GLX_REPEAT;
    }

    if (!window->lockKeyMods)
        mods &= ~(GLX_MOD_CAPS_LOCK | GLX_MOD_NUM_LOCK);

    if (window->callbacks.key)
        window->callbacks.key((GLXwindow*) window, key, scancode, action, mods);
}

// Notifies shared code of a Unicode codepoint input event
// The 'plain' parameter determines whether to emit a regular character event
//
void _glxInputChar(_GLXwindow* window, uint32_t codepoint, int mods, GLXbool plain)
{
    assert(window != NULL);
    assert(mods == (mods & GLX_MOD_MASK));
    assert(plain == GLX_TRUE || plain == GLX_FALSE);

    if (codepoint < 32 || (codepoint > 126 && codepoint < 160))
        return;

    if (!window->lockKeyMods)
        mods &= ~(GLX_MOD_CAPS_LOCK | GLX_MOD_NUM_LOCK);

    if (window->callbacks.charmods)
        window->callbacks.charmods((GLXwindow*) window, codepoint, mods);

    if (plain)
    {
        if (window->callbacks.character)
            window->callbacks.character((GLXwindow*) window, codepoint);
    }
}

// Notifies shared code of a scroll event
//
void _glxInputScroll(_GLXwindow* window, double xoffset, double yoffset)
{
    assert(window != NULL);
    assert(isfinite(xoffset));
    assert(isfinite(yoffset));

    if (window->callbacks.scroll)
        window->callbacks.scroll((GLXwindow*) window, xoffset, yoffset);
}

// Notifies shared code of a mouse button click event
//
void _glxInputMouseClick(_GLXwindow* window, int button, int action, int mods)
{
    assert(window != NULL);
    assert(button >= 0);
    assert(action == GLX_PRESS || action == GLX_RELEASE);
    assert(mods == (mods & GLX_MOD_MASK));

    if (button < 0 || (!window->disableMouseButtonLimit && button > GLX_MOUSE_BUTTON_LAST))
        return;

    if (!window->lockKeyMods)
        mods &= ~(GLX_MOD_CAPS_LOCK | GLX_MOD_NUM_LOCK);

    if (button <= GLX_MOUSE_BUTTON_LAST)
    {
        if (action == GLX_RELEASE && window->stickyMouseButtons)
            window->mouseButtons[button] = _GLX_STICK;
        else
            window->mouseButtons[button] = (char) action;
    }

    if (window->callbacks.mouseButton)
        window->callbacks.mouseButton((GLXwindow*) window, button, action, mods);
}

// Notifies shared code of a cursor motion event
// The position is specified in content area relative screen coordinates
//
void _glxInputCursorPos(_GLXwindow* window, double xpos, double ypos)
{
    assert(window != NULL);
    assert(isfinite(xpos));
    assert(isfinite(ypos));

    if (window->virtualCursorPosX == xpos && window->virtualCursorPosY == ypos)
        return;

    window->virtualCursorPosX = xpos;
    window->virtualCursorPosY = ypos;

    if (window->callbacks.cursorPos)
        window->callbacks.cursorPos((GLXwindow*) window, xpos, ypos);
}

// Notifies shared code of a cursor enter/leave event
//
void _glxInputCursorEnter(_GLXwindow* window, GLXbool entered)
{
    assert(window != NULL);
    assert(entered == GLX_TRUE || entered == GLX_FALSE);

    if (window->callbacks.cursorEnter)
        window->callbacks.cursorEnter((GLXwindow*) window, entered);
}

// Notifies shared code of files or directories dropped on a window
//
void _glxInputDrop(_GLXwindow* window, int count, const char** paths)
{
    assert(window != NULL);
    assert(count > 0);
    assert(paths != NULL);

    if (window->callbacks.drop)
        window->callbacks.drop((GLXwindow*) window, count, paths);
}

// Notifies shared code of a joystick connection or disconnection
//
void _glxInputJoystick(_GLXjoystick* js, int event)
{
    assert(js != NULL);
    assert(event == GLX_CONNECTED || event == GLX_DISCONNECTED);

    if (event == GLX_CONNECTED)
        js->connected = GLX_TRUE;
    else if (event == GLX_DISCONNECTED)
        js->connected = GLX_FALSE;

    if (_glx.callbacks.joystick)
        _glx.callbacks.joystick((int) (js - _glx.joysticks), event);
}

// Notifies shared code of the new value of a joystick axis
//
void _glxInputJoystickAxis(_GLXjoystick* js, int axis, float value)
{
    assert(js != NULL);
    assert(axis >= 0);
    assert(axis < js->axisCount);
    assert(isfinite(value));

    js->axes[axis] = value;
}

// Notifies shared code of the new value of a joystick button
//
void _glxInputJoystickButton(_GLXjoystick* js, int button, char value)
{
    assert(js != NULL);
    assert(button >= 0);
    assert(button < js->buttonCount);
    assert(value == GLX_PRESS || value == GLX_RELEASE);

    js->buttons[button] = value;
}

// Notifies shared code of the new value of a joystick hat
//
void _glxInputJoystickHat(_GLXjoystick* js, int hat, char value)
{
    int base;

    assert(js != NULL);
    assert(hat >= 0);
    assert(hat < js->hatCount);

    // Valid hat values only use the least significant nibble
    assert((value & 0xf0) == 0);
    // Valid hat values do not have both bits of an axis set
    assert((value & GLX_HAT_LEFT) == 0 || (value & GLX_HAT_RIGHT) == 0);
    assert((value & GLX_HAT_UP) == 0 || (value & GLX_HAT_DOWN) == 0);

    base = js->buttonCount + hat * 4;

    js->buttons[base + 0] = (value & 0x01) ? GLX_PRESS : GLX_RELEASE;
    js->buttons[base + 1] = (value & 0x02) ? GLX_PRESS : GLX_RELEASE;
    js->buttons[base + 2] = (value & 0x04) ? GLX_PRESS : GLX_RELEASE;
    js->buttons[base + 3] = (value & 0x08) ? GLX_PRESS : GLX_RELEASE;

    js->hats[hat] = value;
}


//////////////////////////////////////////////////////////////////////////
//////                       GLX internal API                      //////
//////////////////////////////////////////////////////////////////////////

// Füllt die eingebaute Zuordnungsliste aus der SDL-kompatiblen Datenbank.
// Die DB liefert bereits aufgelöste evdev-Indizes, Invertierungen und Hat-Bits;
// parseMapping übernimmt Skalierung und Plattformfilter. Fällt die DB aus,
// bleibt die klassische eingebettete Liste als Rückfall erhalten.
//
void _glxInitGamepadMappings(void)
{
    const char* platform = _glx.platform.getMappingName();
    char line[1024];
    int i;

    if (platform && glxGamepadDatabaseLoad(NULL))
    {
        const int count = glxGamepadDatabaseCount();
        _glx.mappings = _glx_calloc((size_t) count, sizeof(_GLXmapping));
        for (i = 0;  i < count;  i++)
        {
            if (!_glxGamepadDatabaseMappingLine(i, platform, line, sizeof(line)))
                continue;
            if (parseMapping(&_glx.mappings[_glx.mappingCount], line))
                _glx.mappingCount++;
        }
    }

    if (!_glx.mappingCount)
    {
        const size_t count = sizeof(_glxDefaultMappings) / sizeof(char*);
        _glx.mappings = _glx_calloc(count, sizeof(_GLXmapping));
        for (i = 0;  i < (int) count;  i++)
        {
            if (parseMapping(&_glx.mappings[_glx.mappingCount], _glxDefaultMappings[i]))
                _glx.mappingCount++;
        }
    }
}

// Returns an available joystick object with arrays and name allocated
//
_GLXjoystick* _glxAllocJoystick(const char* name,
                                  const char* guid,
                                  int axisCount,
                                  int buttonCount,
                                  int hatCount)
{
    int jid;
    _GLXjoystick* js;

    for (jid = 0;  jid <= GLX_JOYSTICK_LAST;  jid++)
    {
        if (!_glx.joysticks[jid].allocated)
            break;
    }

    if (jid > GLX_JOYSTICK_LAST)
        return NULL;

    js = _glx.joysticks + jid;
    js->allocated   = GLX_TRUE;
    js->axes        = _glx_calloc(axisCount, sizeof(float));
    js->buttons     = _glx_calloc(buttonCount + (size_t) hatCount * 4, 1);
    js->hats        = _glx_calloc(hatCount, 1);
    js->axisCount   = axisCount;
    js->buttonCount = buttonCount;
    js->hatCount    = hatCount;

    strncpy(js->name, name, sizeof(js->name) - 1);
    strncpy(js->guid, guid, sizeof(js->guid) - 1);
    js->mapping = findValidMapping(js);

    return js;
}

// Frees arrays and name and flags the joystick object as unused
//
void _glxFreeJoystick(_GLXjoystick* js)
{
    _glx_free(js->axes);
    _glx_free(js->buttons);
    _glx_free(js->hats);
    memset(js, 0, sizeof(_GLXjoystick));
}

// Center the cursor in the content area of the specified window
//
void _glxCenterCursorInContentArea(_GLXwindow* window)
{
    int width, height;

    _glx.platform.getWindowSize(window, &width, &height);
    _glx.platform.setCursorPos(window, width / 2.0, height / 2.0);
}


//////////////////////////////////////////////////////////////////////////
//////                        GLX public API                       //////
//////////////////////////////////////////////////////////////////////////

GLXAPI int glxGetInputMode(GLXwindow* handle, int mode)
{
    _GLX_REQUIRE_INIT_OR_RETURN(0);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    switch (mode)
    {
        case GLX_CURSOR:
            return window->cursorMode;
        case GLX_STICKY_KEYS:
            return window->stickyKeys;
        case GLX_STICKY_MOUSE_BUTTONS:
            return window->stickyMouseButtons;
        case GLX_LOCK_KEY_MODS:
            return window->lockKeyMods;
        case GLX_RAW_MOUSE_MOTION:
            return window->rawMouseMotion;
        case GLX_UNLIMITED_MOUSE_BUTTONS:
            return window->disableMouseButtonLimit;
    }

    _glxInputError(GLX_INVALID_ENUM, "Invalid input mode 0x%08X", mode);
    return 0;
}

GLXAPI void glxSetInputMode(GLXwindow* handle, int mode, int value)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    switch (mode)
    {
        case GLX_CURSOR:
        {
            if (value != GLX_CURSOR_NORMAL &&
                value != GLX_CURSOR_HIDDEN &&
                value != GLX_CURSOR_DISABLED &&
                value != GLX_CURSOR_CAPTURED)
            {
                _glxInputError(GLX_INVALID_ENUM,
                                "Invalid cursor mode 0x%08X",
                                value);
                return;
            }

            if (window->cursorMode == value)
                return;

            window->cursorMode = value;

            _glx.platform.getCursorPos(window,
                                        &window->virtualCursorPosX,
                                        &window->virtualCursorPosY);
            _glx.platform.setCursorMode(window, value);
            return;
        }

        case GLX_STICKY_KEYS:
        {
            value = value ? GLX_TRUE : GLX_FALSE;
            if (window->stickyKeys == value)
                return;

            if (!value)
            {
                int i;

                // Release all sticky keys
                for (i = 0;  i <= GLX_KEY_LAST;  i++)
                {
                    if (window->keys[i] == _GLX_STICK)
                        window->keys[i] = GLX_RELEASE;
                }
            }

            window->stickyKeys = value;
            return;
        }

        case GLX_STICKY_MOUSE_BUTTONS:
        {
            value = value ? GLX_TRUE : GLX_FALSE;
            if (window->stickyMouseButtons == value)
                return;

            if (!value)
            {
                int i;

                // Release all sticky mouse buttons
                for (i = 0;  i <= GLX_MOUSE_BUTTON_LAST;  i++)
                {
                    if (window->mouseButtons[i] == _GLX_STICK)
                        window->mouseButtons[i] = GLX_RELEASE;
                }
            }

            window->stickyMouseButtons = value;
            return;
        }

        case GLX_LOCK_KEY_MODS:
        {
            window->lockKeyMods = value ? GLX_TRUE : GLX_FALSE;
            return;
        }

        case GLX_RAW_MOUSE_MOTION:
        {
            if (!_glx.platform.rawMouseMotionSupported())
            {
                _glxInputError(GLX_PLATFORM_ERROR,
                                "Raw mouse motion is not supported on this system");
                return;
            }

            value = value ? GLX_TRUE : GLX_FALSE;
            if (window->rawMouseMotion == value)
                return;

            window->rawMouseMotion = value;
            _glx.platform.setRawMouseMotion(window, value);
            return;
        }

        case GLX_UNLIMITED_MOUSE_BUTTONS:
        {
            window->disableMouseButtonLimit = value ? GLX_TRUE : GLX_FALSE;
            return;
        }
    }

    _glxInputError(GLX_INVALID_ENUM, "Invalid input mode 0x%08X", mode);
}

GLXAPI int glxRawMouseMotionSupported(void)
{
    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);
    return _glx.platform.rawMouseMotionSupported();
}

GLXAPI const char* glxGetKeyName(int key, int scancode)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (key != GLX_KEY_UNKNOWN)
    {
        if (key < GLX_KEY_SPACE || key > GLX_KEY_LAST)
        {
            _glxInputError(GLX_INVALID_ENUM, "Invalid key %i", key);
            return NULL;
        }

        if (key != GLX_KEY_KP_EQUAL &&
            (key < GLX_KEY_KP_0 || key > GLX_KEY_KP_ADD) &&
            (key < GLX_KEY_APOSTROPHE || key > GLX_KEY_WORLD_2))
        {
            return NULL;
        }

        scancode = _glx.platform.getKeyScancode(key);
    }

    return _glx.platform.getScancodeName(scancode);
}

GLXAPI int glxGetKeyScancode(int key)
{
    _GLX_REQUIRE_INIT_OR_RETURN(0);

    if (key < GLX_KEY_SPACE || key > GLX_KEY_LAST)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid key %i", key);
        return -1;
    }

    return _glx.platform.getKeyScancode(key);
}

GLXAPI int glxGetKey(GLXwindow* handle, int key)
{
    _GLX_REQUIRE_INIT_OR_RETURN(GLX_RELEASE);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (key < GLX_KEY_SPACE || key > GLX_KEY_LAST)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid key %i", key);
        return GLX_RELEASE;
    }

    if (window->keys[key] == _GLX_STICK)
    {
        // Sticky mode: release key now
        window->keys[key] = GLX_RELEASE;
        return GLX_PRESS;
    }

    return (int) window->keys[key];
}

GLXAPI int glxGetMouseButton(GLXwindow* handle, int button)
{
    _GLX_REQUIRE_INIT_OR_RETURN(GLX_RELEASE);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (button < GLX_MOUSE_BUTTON_1 || button > GLX_MOUSE_BUTTON_LAST)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid mouse button %i", button);
        return GLX_RELEASE;
    }

    if (window->mouseButtons[button] == _GLX_STICK)
    {
        // Sticky mode: release mouse button now
        window->mouseButtons[button] = GLX_RELEASE;
        return GLX_PRESS;
    }

    return (int) window->mouseButtons[button];
}

GLXAPI void glxGetCursorPos(GLXwindow* handle, double* xpos, double* ypos)
{
    if (xpos)
        *xpos = 0;
    if (ypos)
        *ypos = 0;

    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (window->cursorMode == GLX_CURSOR_DISABLED)
    {
        if (xpos)
            *xpos = window->virtualCursorPosX;
        if (ypos)
            *ypos = window->virtualCursorPosY;
    }
    else
        _glx.platform.getCursorPos(window, xpos, ypos);
}

GLXAPI void glxSetCursorPos(GLXwindow* handle, double xpos, double ypos)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (!isfinite(xpos) || !isfinite(ypos))
    {
        _glxInputError(GLX_INVALID_VALUE,
                        "Invalid cursor position %f %f",
                        xpos, ypos);
        return;
    }

    if (!_glx.platform.windowFocused(window))
        return;

    if (window->cursorMode == GLX_CURSOR_DISABLED)
    {
        // Only update the accumulated position if the cursor is disabled
        window->virtualCursorPosX = xpos;
        window->virtualCursorPosY = ypos;
    }
    else
    {
        // Update system cursor position
        _glx.platform.setCursorPos(window, xpos, ypos);
    }
}

GLXAPI GLXcursor* glxCreateCursor(const GLXimage* image, int xhot, int yhot)
{
    _GLXcursor* cursor;

    assert(image != NULL);
    assert(image->pixels != NULL);

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (image->width <= 0 || image->height <= 0)
    {
        _glxInputError(GLX_INVALID_VALUE, "Invalid image dimensions for cursor");
        return NULL;
    }

    cursor = _glx_calloc(1, sizeof(_GLXcursor));
    cursor->next = _glx.cursorListHead;
    _glx.cursorListHead = cursor;

    if (!_glx.platform.createCursor(cursor, image, xhot, yhot))
    {
        glxDestroyCursor((GLXcursor*) cursor);
        return NULL;
    }

    return (GLXcursor*) cursor;
}

GLXAPI GLXcursor* glxCreateStandardCursor(int shape)
{
    _GLXcursor* cursor;

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (shape != GLX_ARROW_CURSOR &&
        shape != GLX_IBEAM_CURSOR &&
        shape != GLX_CROSSHAIR_CURSOR &&
        shape != GLX_POINTING_HAND_CURSOR &&
        shape != GLX_RESIZE_EW_CURSOR &&
        shape != GLX_RESIZE_NS_CURSOR &&
        shape != GLX_RESIZE_NWSE_CURSOR &&
        shape != GLX_RESIZE_NESW_CURSOR &&
        shape != GLX_RESIZE_ALL_CURSOR &&
        shape != GLX_NOT_ALLOWED_CURSOR)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid standard cursor 0x%08X", shape);
        return NULL;
    }

    cursor = _glx_calloc(1, sizeof(_GLXcursor));
    cursor->next = _glx.cursorListHead;
    _glx.cursorListHead = cursor;

    if (!_glx.platform.createStandardCursor(cursor, shape))
    {
        glxDestroyCursor((GLXcursor*) cursor);
        return NULL;
    }

    return (GLXcursor*) cursor;
}

GLXAPI void glxDestroyCursor(GLXcursor* handle)
{
    _GLX_REQUIRE_INIT();

    _GLXcursor* cursor = (_GLXcursor*) handle;

    if (cursor == NULL)
        return;

    // Make sure the cursor is not being used by any window
    {
        _GLXwindow* window;

        for (window = _glx.windowListHead;  window;  window = window->next)
        {
            if (window->cursor == cursor)
                glxSetCursor((GLXwindow*) window, NULL);
        }
    }

    _glx.platform.destroyCursor(cursor);

    // Unlink cursor from global linked list
    {
        _GLXcursor** prev = &_glx.cursorListHead;

        while (*prev != cursor)
            prev = &((*prev)->next);

        *prev = cursor->next;
    }

    _glx_free(cursor);
}

GLXAPI void glxSetCursor(GLXwindow* windowHandle, GLXcursor* cursorHandle)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) windowHandle;
    _GLXcursor* cursor = (_GLXcursor*) cursorHandle;
    assert(window != NULL);

    window->cursor = cursor;

    _glx.platform.setCursor(window, cursor);
}

GLXAPI GLXkeyfun glxSetKeyCallback(GLXwindow* handle, GLXkeyfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXkeyfun, window->callbacks.key, cbfun);
    return cbfun;
}

GLXAPI GLXcharfun glxSetCharCallback(GLXwindow* handle, GLXcharfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXcharfun, window->callbacks.character, cbfun);
    return cbfun;
}

GLXAPI GLXcharmodsfun glxSetCharModsCallback(GLXwindow* handle, GLXcharmodsfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXcharmodsfun, window->callbacks.charmods, cbfun);
    return cbfun;
}

GLXAPI GLXmousebuttonfun glxSetMouseButtonCallback(GLXwindow* handle,
                                                      GLXmousebuttonfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXmousebuttonfun, window->callbacks.mouseButton, cbfun);
    return cbfun;
}

GLXAPI GLXcursorposfun glxSetCursorPosCallback(GLXwindow* handle,
                                                  GLXcursorposfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXcursorposfun, window->callbacks.cursorPos, cbfun);
    return cbfun;
}

GLXAPI GLXcursorenterfun glxSetCursorEnterCallback(GLXwindow* handle,
                                                      GLXcursorenterfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXcursorenterfun, window->callbacks.cursorEnter, cbfun);
    return cbfun;
}

GLXAPI GLXscrollfun glxSetScrollCallback(GLXwindow* handle,
                                            GLXscrollfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXscrollfun, window->callbacks.scroll, cbfun);
    return cbfun;
}

GLXAPI GLXdropfun glxSetDropCallback(GLXwindow* handle, GLXdropfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXdropfun, window->callbacks.drop, cbfun);
    return cbfun;
}

GLXAPI int glxJoystickPresent(int jid)
{
    _GLXjoystick* js;

    assert(jid >= GLX_JOYSTICK_1);
    assert(jid <= GLX_JOYSTICK_LAST);

    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    if (jid < 0 || jid > GLX_JOYSTICK_LAST)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid joystick ID %i", jid);
        return GLX_FALSE;
    }

    if (!initJoysticks())
        return GLX_FALSE;

    js = _glx.joysticks + jid;
    if (!js->connected)
        return GLX_FALSE;

    return _glx.platform.pollJoystick(js, _GLX_POLL_PRESENCE);
}

GLXAPI const float* glxGetJoystickAxes(int jid, int* count)
{
    _GLXjoystick* js;

    assert(jid >= GLX_JOYSTICK_1);
    assert(jid <= GLX_JOYSTICK_LAST);
    assert(count != NULL);

    *count = 0;

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (jid < 0 || jid > GLX_JOYSTICK_LAST)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid joystick ID %i", jid);
        return NULL;
    }

    if (!initJoysticks())
        return NULL;

    js = _glx.joysticks + jid;
    if (!js->connected)
        return NULL;

    if (!_glx.platform.pollJoystick(js, _GLX_POLL_AXES))
        return NULL;

    *count = js->axisCount;
    return js->axes;
}

GLXAPI const unsigned char* glxGetJoystickButtons(int jid, int* count)
{
    _GLXjoystick* js;

    assert(jid >= GLX_JOYSTICK_1);
    assert(jid <= GLX_JOYSTICK_LAST);
    assert(count != NULL);

    *count = 0;

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (jid < 0 || jid > GLX_JOYSTICK_LAST)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid joystick ID %i", jid);
        return NULL;
    }

    if (!initJoysticks())
        return NULL;

    js = _glx.joysticks + jid;
    if (!js->connected)
        return NULL;

    if (!_glx.platform.pollJoystick(js, _GLX_POLL_BUTTONS))
        return NULL;

    if (_glx.hints.init.hatButtons)
        *count = js->buttonCount + js->hatCount * 4;
    else
        *count = js->buttonCount;

    return js->buttons;
}

GLXAPI const unsigned char* glxGetJoystickHats(int jid, int* count)
{
    _GLXjoystick* js;

    assert(jid >= GLX_JOYSTICK_1);
    assert(jid <= GLX_JOYSTICK_LAST);
    assert(count != NULL);

    *count = 0;

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (jid < 0 || jid > GLX_JOYSTICK_LAST)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid joystick ID %i", jid);
        return NULL;
    }

    if (!initJoysticks())
        return NULL;

    js = _glx.joysticks + jid;
    if (!js->connected)
        return NULL;

    if (!_glx.platform.pollJoystick(js, _GLX_POLL_BUTTONS))
        return NULL;

    *count = js->hatCount;
    return js->hats;
}

GLXAPI const char* glxGetJoystickName(int jid)
{
    _GLXjoystick* js;

    assert(jid >= GLX_JOYSTICK_1);
    assert(jid <= GLX_JOYSTICK_LAST);

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (jid < 0 || jid > GLX_JOYSTICK_LAST)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid joystick ID %i", jid);
        return NULL;
    }

    if (!initJoysticks())
        return NULL;

    js = _glx.joysticks + jid;
    if (!js->connected)
        return NULL;

    if (!_glx.platform.pollJoystick(js, _GLX_POLL_PRESENCE))
        return NULL;

    return js->name;
}

GLXAPI const char* glxGetJoystickGUID(int jid)
{
    _GLXjoystick* js;

    assert(jid >= GLX_JOYSTICK_1);
    assert(jid <= GLX_JOYSTICK_LAST);

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (jid < 0 || jid > GLX_JOYSTICK_LAST)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid joystick ID %i", jid);
        return NULL;
    }

    if (!initJoysticks())
        return NULL;

    js = _glx.joysticks + jid;
    if (!js->connected)
        return NULL;

    if (!_glx.platform.pollJoystick(js, _GLX_POLL_PRESENCE))
        return NULL;

    return js->guid;
}

GLXAPI void glxSetJoystickUserPointer(int jid, void* pointer)
{
    _GLXjoystick* js;

    assert(jid >= GLX_JOYSTICK_1);
    assert(jid <= GLX_JOYSTICK_LAST);

    _GLX_REQUIRE_INIT();

    js = _glx.joysticks + jid;
    if (!js->allocated)
        return;

    js->userPointer = pointer;
}

GLXAPI void* glxGetJoystickUserPointer(int jid)
{
    _GLXjoystick* js;

    assert(jid >= GLX_JOYSTICK_1);
    assert(jid <= GLX_JOYSTICK_LAST);

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    js = _glx.joysticks + jid;
    if (!js->allocated)
        return NULL;

    return js->userPointer;
}

GLXAPI GLXjoystickfun glxSetJoystickCallback(GLXjoystickfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (!initJoysticks())
        return NULL;

    _GLX_SWAP(GLXjoystickfun, _glx.callbacks.joystick, cbfun);
    return cbfun;
}

// Liefert den Joystick für die Force-Feedback-API oder NULL, wenn die
// Plattform keine Umsetzung anbietet. Fehlerhafte IDs melden einen Fehler.
//
static _GLXjoystick* getForceFeedbackJoystick(int jid)
{
    if (jid < GLX_JOYSTICK_1 || jid > GLX_JOYSTICK_LAST)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid joystick ID %i", jid);
        return NULL;
    }

    if (!initJoysticks() || !_glx.platform.hasForceFeedback)
        return NULL;

    _GLXjoystick* js = _glx.joysticks + jid;
    return js->connected ? js : NULL;
}

GLXAPI int glxJoystickHasForceFeedback(int jid)
{
    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    _GLXjoystick* js = getForceFeedbackJoystick(jid);
    return js && _glx.platform.hasForceFeedback(js) ? GLX_TRUE : GLX_FALSE;
}

GLXAPI int glxJoystickRumble(int jid, float lowFrequency,
                             float highFrequency, double seconds)
{
    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    if (!isfinite(lowFrequency) || !isfinite(highFrequency) ||
        !isfinite(seconds) || lowFrequency < 0.f || lowFrequency > 1.f ||
        highFrequency < 0.f || highFrequency > 1.f || seconds < 0.0)
    {
        _glxInputError(GLX_INVALID_VALUE, "Invalid force feedback parameters");
        return GLX_FALSE;
    }

    _GLXjoystick* js = getForceFeedbackJoystick(jid);
    if (!js || !_glx.platform.playRumble)
        return GLX_FALSE;
    return _glx.platform.playRumble(js, lowFrequency, highFrequency, seconds) ?
           GLX_TRUE : GLX_FALSE;
}

GLXAPI int glxJoystickPlayEffect(int jid, int effect, float strength, double seconds)
{
    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    if (effect < GLX_EFFECT_RUMBLE || effect > GLX_EFFECT_SPRING ||
        !isfinite(strength) || !isfinite(seconds) ||
        strength < 0.f || strength > 1.f || seconds < 0.0)
    {
        _glxInputError(GLX_INVALID_VALUE, "Invalid force feedback effect");
        return GLX_FALSE;
    }

    _GLXjoystick* js = getForceFeedbackJoystick(jid);
    if (!js || !_glx.platform.playEffect)
        return GLX_FALSE;
    return _glx.platform.playEffect(js, effect, strength, seconds) ?
           GLX_TRUE : GLX_FALSE;
}

GLXAPI int glxJoystickStopEffects(int jid)
{
    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    _GLXjoystick* js = getForceFeedbackJoystick(jid);
    if (!js || !_glx.platform.stopEffects)
        return GLX_FALSE;
    return _glx.platform.stopEffects(js) ? GLX_TRUE : GLX_FALSE;
}

GLXAPI int glxJoystickCloseForceFeedback(int jid)
{
    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    _GLXjoystick* js = getForceFeedbackJoystick(jid);
    if (!js || !_glx.platform.closeForceFeedback)
        return GLX_FALSE;
    _glx.platform.closeForceFeedback(js);
    return GLX_TRUE;
}

GLXAPI int glxUpdateGamepadMappings(const char* string)
{
    int jid;
    const char* c = string;

    assert(string != NULL);

    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    while (*c)
    {
        if ((*c >= '0' && *c <= '9') ||
            (*c >= 'a' && *c <= 'f') ||
            (*c >= 'A' && *c <= 'F'))
        {
            char line[1024];

            const size_t length = strcspn(c, "\r\n");
            if (length < sizeof(line))
            {
                _GLXmapping mapping = {{0}};

                memcpy(line, c, length);
                line[length] = '\0';

                if (parseMapping(&mapping, line))
                {
                    _GLXmapping* previous = findMapping(mapping.guid);
                    if (previous)
                        *previous = mapping;
                    else
                    {
                        _glx.mappingCount++;
                        _glx.mappings =
                            _glx_realloc(_glx.mappings,
                                          sizeof(_GLXmapping) * _glx.mappingCount);
                        _glx.mappings[_glx.mappingCount - 1] = mapping;
                    }
                }
            }

            c += length;
        }
        else
        {
            c += strcspn(c, "\r\n");
            c += strspn(c, "\r\n");
        }
    }

    for (jid = 0;  jid <= GLX_JOYSTICK_LAST;  jid++)
    {
        _GLXjoystick* js = _glx.joysticks + jid;
        if (js->connected)
            js->mapping = findValidMapping(js);
    }

    return GLX_TRUE;
}

GLXAPI int glxJoystickIsGamepad(int jid)
{
    _GLXjoystick* js;

    assert(jid >= GLX_JOYSTICK_1);
    assert(jid <= GLX_JOYSTICK_LAST);

    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    if (jid < 0 || jid > GLX_JOYSTICK_LAST)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid joystick ID %i", jid);
        return GLX_FALSE;
    }

    if (!initJoysticks())
        return GLX_FALSE;

    js = _glx.joysticks + jid;
    if (!js->connected)
        return GLX_FALSE;

    if (!_glx.platform.pollJoystick(js, _GLX_POLL_PRESENCE))
        return GLX_FALSE;

    return js->mapping != NULL;
}

GLXAPI const char* glxGetGamepadName(int jid)
{
    _GLXjoystick* js;

    assert(jid >= GLX_JOYSTICK_1);
    assert(jid <= GLX_JOYSTICK_LAST);

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (jid < 0 || jid > GLX_JOYSTICK_LAST)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid joystick ID %i", jid);
        return NULL;
    }

    if (!initJoysticks())
        return NULL;

    js = _glx.joysticks + jid;
    if (!js->connected)
        return NULL;

    if (!_glx.platform.pollJoystick(js, _GLX_POLL_PRESENCE))
        return NULL;

    if (!js->mapping)
        return NULL;

    return js->mapping->name;
}

GLXAPI int glxGetGamepadState(int jid, GLXgamepadstate* state)
{
    int i;
    _GLXjoystick* js;

    assert(jid >= GLX_JOYSTICK_1);
    assert(jid <= GLX_JOYSTICK_LAST);
    assert(state != NULL);

    memset(state, 0, sizeof(GLXgamepadstate));

    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    if (jid < 0 || jid > GLX_JOYSTICK_LAST)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid joystick ID %i", jid);
        return GLX_FALSE;
    }

    if (!initJoysticks())
        return GLX_FALSE;

    js = _glx.joysticks + jid;
    if (!js->connected)
        return GLX_FALSE;

    if (!_glx.platform.pollJoystick(js, _GLX_POLL_ALL))
        return GLX_FALSE;

    if (!js->mapping)
        return GLX_FALSE;

    for (i = 0;  i <= GLX_GAMEPAD_BUTTON_LAST;  i++)
    {
        const _GLXmapelement* e = js->mapping->buttons + i;
        if (e->type == _GLX_JOYSTICK_AXIS)
        {
            const float value = js->axes[e->index] * e->axisScale + e->axisOffset;
            // HACK: This should be baked into the value transform
            // TODO: Bake into transform when implementing output modifiers
            if (e->axisOffset < 0 || (e->axisOffset == 0 && e->axisScale > 0))
            {
                if (value >= 0.f)
                    state->buttons[i] = GLX_PRESS;
            }
            else
            {
                if (value <= 0.f)
                    state->buttons[i] = GLX_PRESS;
            }
        }
        else if (e->type == _GLX_JOYSTICK_HATBIT)
        {
            const unsigned int hat = e->index >> 4;
            const unsigned int bit = e->index & 0xf;
            if (js->hats[hat] & bit)
                state->buttons[i] = GLX_PRESS;
        }
        else if (e->type == _GLX_JOYSTICK_BUTTON)
            state->buttons[i] = js->buttons[e->index];
    }

    for (i = 0;  i <= GLX_GAMEPAD_AXIS_LAST;  i++)
    {
        const _GLXmapelement* e = js->mapping->axes + i;
        if (e->type == _GLX_JOYSTICK_AXIS)
        {
            const float value = js->axes[e->index] * e->axisScale + e->axisOffset;
            state->axes[i] = fminf(fmaxf(value, -1.f), 1.f);
        }
        else if (e->type == _GLX_JOYSTICK_HATBIT)
        {
            const unsigned int hat = e->index >> 4;
            const unsigned int bit = e->index & 0xf;
            if (js->hats[hat] & bit)
                state->axes[i] = 1.f;
            else
                state->axes[i] = -1.f;
        }
        else if (e->type == _GLX_JOYSTICK_BUTTON)
            state->axes[i] = js->buttons[e->index] * 2.f - 1.f;
    }

    return GLX_TRUE;
}

GLXAPI void glxSetClipboardString(GLXwindow* handle, const char* string)
{
    assert(string != NULL);

    _GLX_REQUIRE_INIT();
    _glx.platform.setClipboardString(string);
}

GLXAPI const char* glxGetClipboardString(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);
    return _glx.platform.getClipboardString();
}

GLXAPI double glxGetTime(void)
{
    _GLX_REQUIRE_INIT_OR_RETURN(0.0);
    return (double) (_glxPlatformGetTimerValue() - _glx.timer.offset) /
        _glxPlatformGetTimerFrequency();
}

GLXAPI void glxSetTime(double time)
{
    _GLX_REQUIRE_INIT();

    if (!isfinite(time) || time < 0.0 || time > 18446744073.0)
    {
        _glxInputError(GLX_INVALID_VALUE, "Invalid time %f", time);
        return;
    }

    _glx.timer.offset = _glxPlatformGetTimerValue() -
        (uint64_t) (time * _glxPlatformGetTimerFrequency());
}

GLXAPI uint64_t glxGetTimerValue(void)
{
    _GLX_REQUIRE_INIT_OR_RETURN(0);
    return _glxPlatformGetTimerValue();
}

GLXAPI uint64_t glxGetTimerFrequency(void)
{
    _GLX_REQUIRE_INIT_OR_RETURN(0);
    return _glxPlatformGetTimerFrequency();
}

