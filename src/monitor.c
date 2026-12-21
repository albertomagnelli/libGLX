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

#include <assert.h>
#include <math.h>
#include <float.h>
#include <string.h>
#include <stdlib.h>
#include <limits.h>


// Lexically compare video modes, used by qsort
//
static int compareVideoModes(const void* fp, const void* sp)
{
    const GLXvidmode* fm = fp;
    const GLXvidmode* sm = sp;
    const int fbpp = fm->redBits + fm->greenBits + fm->blueBits;
    const int sbpp = sm->redBits + sm->greenBits + sm->blueBits;
    const int farea = fm->width * fm->height;
    const int sarea = sm->width * sm->height;

    // First sort on color bits per pixel
    if (fbpp != sbpp)
        return fbpp - sbpp;

    // Then sort on screen area
    if (farea != sarea)
        return farea - sarea;

    // Then sort on width
    if (fm->width != sm->width)
        return fm->width - sm->width;

    // Lastly sort on refresh rate
    return fm->refreshRate - sm->refreshRate;
}

// Retrieves the available modes for the specified monitor
//
static GLXbool refreshVideoModes(_GLXmonitor* monitor)
{
    int modeCount;
    GLXvidmode* modes;

    if (monitor->modes)
        return GLX_TRUE;

    modes = _glx.platform.getVideoModes(monitor, &modeCount);
    if (!modes)
        return GLX_FALSE;

    qsort(modes, modeCount, sizeof(GLXvidmode), compareVideoModes);

    _glx_free(monitor->modes);
    monitor->modes = modes;
    monitor->modeCount = modeCount;

    return GLX_TRUE;
}


//////////////////////////////////////////////////////////////////////////
//////                         GLX event API                       //////
//////////////////////////////////////////////////////////////////////////

// Notifies shared code of a monitor connection or disconnection
//
void _glxInputMonitor(_GLXmonitor* monitor, int action, int placement)
{
    assert(monitor != NULL);
    assert(action == GLX_CONNECTED || action == GLX_DISCONNECTED);
    assert(placement == _GLX_INSERT_FIRST || placement == _GLX_INSERT_LAST);

    if (action == GLX_CONNECTED)
    {
        _glx.monitorCount++;
        _glx.monitors =
            _glx_realloc(_glx.monitors,
                          sizeof(_GLXmonitor*) * _glx.monitorCount);

        if (placement == _GLX_INSERT_FIRST)
        {
            memmove(_glx.monitors + 1,
                    _glx.monitors,
                    ((size_t) _glx.monitorCount - 1) * sizeof(_GLXmonitor*));
            _glx.monitors[0] = monitor;
        }
        else
            _glx.monitors[_glx.monitorCount - 1] = monitor;
    }
    else if (action == GLX_DISCONNECTED)
    {
        int i;
        _GLXwindow* window;

        for (window = _glx.windowListHead;  window;  window = window->next)
        {
            if (window->monitor == monitor)
            {
                int width, height, xoff, yoff;
                _glx.platform.getWindowSize(window, &width, &height);
                _glx.platform.setWindowMonitor(window, NULL, 0, 0, width, height, 0);
                _glx.platform.getWindowFrameSize(window, &xoff, &yoff, NULL, NULL);
                _glx.platform.setWindowPos(window, xoff, yoff);
            }
        }

        for (i = 0;  i < _glx.monitorCount;  i++)
        {
            if (_glx.monitors[i] == monitor)
            {
                _glx.monitorCount--;
                memmove(_glx.monitors + i,
                        _glx.monitors + i + 1,
                        ((size_t) _glx.monitorCount - i) * sizeof(_GLXmonitor*));
                break;
            }
        }
    }

    if (_glx.callbacks.monitor)
        _glx.callbacks.monitor((GLXmonitor*) monitor, action);

    if (action == GLX_DISCONNECTED)
        _glxFreeMonitor(monitor);
}

// Notifies shared code that a full screen window has acquired or released
// a monitor
//
void _glxInputMonitorWindow(_GLXmonitor* monitor, _GLXwindow* window)
{
    assert(monitor != NULL);
    monitor->window = window;
}


//////////////////////////////////////////////////////////////////////////
//////                       GLX internal API                      //////
//////////////////////////////////////////////////////////////////////////

// Allocates and returns a monitor object with the specified name and dimensions
//
_GLXmonitor* _glxAllocMonitor(const char* name, int widthMM, int heightMM)
{
    _GLXmonitor* monitor = _glx_calloc(1, sizeof(_GLXmonitor));
    monitor->widthMM = widthMM;
    monitor->heightMM = heightMM;

    strncpy(monitor->name, name, sizeof(monitor->name) - 1);

    return monitor;
}

// Frees a monitor object and any data associated with it
//
void _glxFreeMonitor(_GLXmonitor* monitor)
{
    if (monitor == NULL)
        return;

    _glx.platform.freeMonitor(monitor);

    _glxFreeGammaArrays(&monitor->originalRamp);
    _glxFreeGammaArrays(&monitor->currentRamp);

    _glx_free(monitor->modes);
    _glx_free(monitor);
}

// Allocates red, green and blue value arrays of the specified size
//
void _glxAllocGammaArrays(GLXgammaramp* ramp, unsigned int size)
{
    ramp->red = _glx_calloc(size, sizeof(unsigned short));
    ramp->green = _glx_calloc(size, sizeof(unsigned short));
    ramp->blue = _glx_calloc(size, sizeof(unsigned short));
    ramp->size = size;
}

// Frees the red, green and blue value arrays and clears the struct
//
void _glxFreeGammaArrays(GLXgammaramp* ramp)
{
    _glx_free(ramp->red);
    _glx_free(ramp->green);
    _glx_free(ramp->blue);

    memset(ramp, 0, sizeof(GLXgammaramp));
}

// Chooses the video mode most closely matching the desired one
//
const GLXvidmode* _glxChooseVideoMode(_GLXmonitor* monitor,
                                        const GLXvidmode* desired)
{
    int i;
    unsigned int sizeDiff, leastSizeDiff = UINT_MAX;
    unsigned int rateDiff, leastRateDiff = UINT_MAX;
    unsigned int colorDiff, leastColorDiff = UINT_MAX;
    const GLXvidmode* current;
    const GLXvidmode* closest = NULL;

    if (!refreshVideoModes(monitor))
        return NULL;

    for (i = 0;  i < monitor->modeCount;  i++)
    {
        current = monitor->modes + i;

        colorDiff = 0;

        if (desired->redBits != GLX_DONT_CARE)
            colorDiff += abs(current->redBits - desired->redBits);
        if (desired->greenBits != GLX_DONT_CARE)
            colorDiff += abs(current->greenBits - desired->greenBits);
        if (desired->blueBits != GLX_DONT_CARE)
            colorDiff += abs(current->blueBits - desired->blueBits);

        sizeDiff = abs((current->width - desired->width) *
                       (current->width - desired->width) +
                       (current->height - desired->height) *
                       (current->height - desired->height));

        if (desired->refreshRate != GLX_DONT_CARE)
            rateDiff = abs(current->refreshRate - desired->refreshRate);
        else
            rateDiff = UINT_MAX - current->refreshRate;

        if ((colorDiff < leastColorDiff) ||
            (colorDiff == leastColorDiff && sizeDiff < leastSizeDiff) ||
            (colorDiff == leastColorDiff && sizeDiff == leastSizeDiff && rateDiff < leastRateDiff))
        {
            closest = current;
            leastSizeDiff = sizeDiff;
            leastRateDiff = rateDiff;
            leastColorDiff = colorDiff;
        }
    }

    return closest;
}

// Performs lexical comparison between two @ref GLXvidmode structures
//
int _glxCompareVideoModes(const GLXvidmode* fm, const GLXvidmode* sm)
{
    return compareVideoModes(fm, sm);
}

// Splits a color depth into red, green and blue bit depths
//
void _glxSplitBPP(int bpp, int* red, int* green, int* blue)
{
    int delta;

    // We assume that by 32 the user really meant 24
    if (bpp == 32)
        bpp = 24;

    // Convert "bits per pixel" to red, green & blue sizes

    *red = *green = *blue = bpp / 3;
    delta = bpp - (*red * 3);
    if (delta >= 1)
        *green = *green + 1;

    if (delta == 2)
        *red = *red + 1;
}


//////////////////////////////////////////////////////////////////////////
//////                        GLX public API                       //////
//////////////////////////////////////////////////////////////////////////

GLXAPI GLXmonitor** glxGetMonitors(int* count)
{
    assert(count != NULL);

    *count = 0;

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    *count = _glx.monitorCount;
    return (GLXmonitor**) _glx.monitors;
}

GLXAPI GLXmonitor* glxGetPrimaryMonitor(void)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (!_glx.monitorCount)
        return NULL;

    return (GLXmonitor*) _glx.monitors[0];
}

GLXAPI void glxGetMonitorPos(GLXmonitor* handle, int* xpos, int* ypos)
{
    if (xpos)
        *xpos = 0;
    if (ypos)
        *ypos = 0;

    _GLX_REQUIRE_INIT();

    _GLXmonitor* monitor = (_GLXmonitor*) handle;
    assert(monitor != NULL);

    _glx.platform.getMonitorPos(monitor, xpos, ypos);
}

GLXAPI void glxGetMonitorWorkarea(GLXmonitor* handle,
                                    int* xpos, int* ypos,
                                    int* width, int* height)
{
    if (xpos)
        *xpos = 0;
    if (ypos)
        *ypos = 0;
    if (width)
        *width = 0;
    if (height)
        *height = 0;

    _GLX_REQUIRE_INIT();

    _GLXmonitor* monitor = (_GLXmonitor*) handle;
    assert(monitor != NULL);

    _glx.platform.getMonitorWorkarea(monitor, xpos, ypos, width, height);
}

GLXAPI void glxGetMonitorPhysicalSize(GLXmonitor* handle, int* widthMM, int* heightMM)
{
    if (widthMM)
        *widthMM = 0;
    if (heightMM)
        *heightMM = 0;

    _GLX_REQUIRE_INIT();

    _GLXmonitor* monitor = (_GLXmonitor*) handle;
    assert(monitor != NULL);

    if (widthMM)
        *widthMM = monitor->widthMM;
    if (heightMM)
        *heightMM = monitor->heightMM;
}

GLXAPI void glxGetMonitorContentScale(GLXmonitor* handle,
                                        float* xscale, float* yscale)
{
    if (xscale)
        *xscale = 0.f;
    if (yscale)
        *yscale = 0.f;

    _GLX_REQUIRE_INIT();

    _GLXmonitor* monitor = (_GLXmonitor*) handle;
    assert(monitor != NULL);

    _glx.platform.getMonitorContentScale(monitor, xscale, yscale);
}

GLXAPI const char* glxGetMonitorName(GLXmonitor* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXmonitor* monitor = (_GLXmonitor*) handle;
    assert(monitor != NULL);

    return monitor->name;
}

GLXAPI void glxSetMonitorUserPointer(GLXmonitor* handle, void* pointer)
{
    _GLX_REQUIRE_INIT();

    _GLXmonitor* monitor = (_GLXmonitor*) handle;
    assert(monitor != NULL);

    monitor->userPointer = pointer;
}

GLXAPI void* glxGetMonitorUserPointer(GLXmonitor* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXmonitor* monitor = (_GLXmonitor*) handle;
    assert(monitor != NULL);

    return monitor->userPointer;
}

GLXAPI GLXmonitorfun glxSetMonitorCallback(GLXmonitorfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);
    _GLX_SWAP(GLXmonitorfun, _glx.callbacks.monitor, cbfun);
    return cbfun;
}

GLXAPI const GLXvidmode* glxGetVideoModes(GLXmonitor* handle, int* count)
{
    assert(count != NULL);

    *count = 0;

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXmonitor* monitor = (_GLXmonitor*) handle;
    assert(monitor != NULL);

    if (!refreshVideoModes(monitor))
        return NULL;

    *count = monitor->modeCount;
    return monitor->modes;
}

GLXAPI const GLXvidmode* glxGetVideoMode(GLXmonitor* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXmonitor* monitor = (_GLXmonitor*) handle;
    assert(monitor != NULL);

    if (!_glx.platform.getVideoMode(monitor, &monitor->currentMode))
        return NULL;

    return &monitor->currentMode;
}

GLXAPI void glxSetGamma(GLXmonitor* handle, float gamma)
{
    unsigned int i;
    unsigned short* values;
    GLXgammaramp ramp;
    const GLXgammaramp* original;

    assert(gamma > 0.f);
    assert(isfinite(gamma));

    _GLX_REQUIRE_INIT();

    assert(handle != NULL);

    if (!isfinite(gamma) || gamma <= 0.f)
    {
        _glxInputError(GLX_INVALID_VALUE, "Invalid gamma value %f", gamma);
        return;
    }

    original = glxGetGammaRamp(handle);
    if (!original)
        return;

    values = _glx_calloc(original->size, sizeof(unsigned short));

    for (i = 0;  i < original->size;  i++)
    {
        float value;

        // Calculate intensity
        value = i / (float) (original->size - 1);
        // Apply gamma curve
        value = powf(value, 1.f / gamma) * 65535.f + 0.5f;
        // Clamp to value range
        value = fminf(value, 65535.f);

        values[i] = (unsigned short) value;
    }

    ramp.red = values;
    ramp.green = values;
    ramp.blue = values;
    ramp.size = original->size;

    glxSetGammaRamp(handle, &ramp);
    _glx_free(values);
}

GLXAPI const GLXgammaramp* glxGetGammaRamp(GLXmonitor* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXmonitor* monitor = (_GLXmonitor*) handle;
    assert(monitor != NULL);

    _glxFreeGammaArrays(&monitor->currentRamp);
    if (!_glx.platform.getGammaRamp(monitor, &monitor->currentRamp))
        return NULL;

    return &monitor->currentRamp;
}

GLXAPI void glxSetGammaRamp(GLXmonitor* handle, const GLXgammaramp* ramp)
{
    assert(ramp != NULL);
    assert(ramp->size > 0);
    assert(ramp->red != NULL);
    assert(ramp->green != NULL);
    assert(ramp->blue != NULL);

    _GLX_REQUIRE_INIT();

    _GLXmonitor* monitor = (_GLXmonitor*) handle;
    assert(monitor != NULL);

    if (ramp->size <= 0)
    {
        _glxInputError(GLX_INVALID_VALUE,
                        "Invalid gamma ramp size %i",
                        ramp->size);
        return;
    }

    if (!monitor->originalRamp.size)
    {
        if (!_glx.platform.getGammaRamp(monitor, &monitor->originalRamp))
            return;
    }

    _glx.platform.setGammaRamp(monitor, ramp);
}

