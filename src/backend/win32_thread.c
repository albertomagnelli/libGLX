//========================================================================
// GLX 3.6 Win32 - www.glx.org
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

#if defined(GLX_BUILD_WIN32_THREAD)

#include <assert.h>


//////////////////////////////////////////////////////////////////////////
//////                       GLX platform API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxPlatformCreateTls(_GLXtls* tls)
{
    assert(tls->win32.allocated == GLX_FALSE);

    tls->win32.index = TlsAlloc();
    if (tls->win32.index == TLS_OUT_OF_INDEXES)
    {
        _glxInputError(GLX_PLATFORM_ERROR, "Win32: Failed to allocate TLS index");
        return GLX_FALSE;
    }

    tls->win32.allocated = GLX_TRUE;
    return GLX_TRUE;
}

void _glxPlatformDestroyTls(_GLXtls* tls)
{
    if (tls->win32.allocated)
        TlsFree(tls->win32.index);
    memset(tls, 0, sizeof(_GLXtls));
}

void* _glxPlatformGetTls(_GLXtls* tls)
{
    assert(tls->win32.allocated == GLX_TRUE);
    return TlsGetValue(tls->win32.index);
}

void _glxPlatformSetTls(_GLXtls* tls, void* value)
{
    assert(tls->win32.allocated == GLX_TRUE);
    TlsSetValue(tls->win32.index, value);
}

GLXbool _glxPlatformCreateMutex(_GLXmutex* mutex)
{
    assert(mutex->win32.allocated == GLX_FALSE);
    InitializeCriticalSection(&mutex->win32.section);
    return mutex->win32.allocated = GLX_TRUE;
}

void _glxPlatformDestroyMutex(_GLXmutex* mutex)
{
    if (mutex->win32.allocated)
        DeleteCriticalSection(&mutex->win32.section);
    memset(mutex, 0, sizeof(_GLXmutex));
}

void _glxPlatformLockMutex(_GLXmutex* mutex)
{
    assert(mutex->win32.allocated == GLX_TRUE);
    EnterCriticalSection(&mutex->win32.section);
}

void _glxPlatformUnlockMutex(_GLXmutex* mutex)
{
    assert(mutex->win32.allocated == GLX_TRUE);
    LeaveCriticalSection(&mutex->win32.section);
}

#endif // GLX_BUILD_WIN32_THREAD

