//========================================================================
// GLX 3.6 POSIX - www.glx.org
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

#if defined(GLX_BUILD_POSIX_THREAD)

#include <assert.h>
#include <string.h>


//////////////////////////////////////////////////////////////////////////
//////                       GLX platform API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxPlatformCreateTls(_GLXtls* tls)
{
    assert(tls->posix.allocated == GLX_FALSE);

    if (pthread_key_create(&tls->posix.key, NULL) != 0)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "POSIX: Failed to create context TLS");
        return GLX_FALSE;
    }

    tls->posix.allocated = GLX_TRUE;
    return GLX_TRUE;
}

void _glxPlatformDestroyTls(_GLXtls* tls)
{
    if (tls->posix.allocated)
        pthread_key_delete(tls->posix.key);
    memset(tls, 0, sizeof(_GLXtls));
}

void* _glxPlatformGetTls(_GLXtls* tls)
{
    assert(tls->posix.allocated == GLX_TRUE);
    return pthread_getspecific(tls->posix.key);
}

void _glxPlatformSetTls(_GLXtls* tls, void* value)
{
    assert(tls->posix.allocated == GLX_TRUE);
    pthread_setspecific(tls->posix.key, value);
}

GLXbool _glxPlatformCreateMutex(_GLXmutex* mutex)
{
    assert(mutex->posix.allocated == GLX_FALSE);

    if (pthread_mutex_init(&mutex->posix.handle, NULL) != 0)
    {
        _glxInputError(GLX_PLATFORM_ERROR, "POSIX: Failed to create mutex");
        return GLX_FALSE;
    }

    return mutex->posix.allocated = GLX_TRUE;
}

void _glxPlatformDestroyMutex(_GLXmutex* mutex)
{
    if (mutex->posix.allocated)
        pthread_mutex_destroy(&mutex->posix.handle);
    memset(mutex, 0, sizeof(_GLXmutex));
}

void _glxPlatformLockMutex(_GLXmutex* mutex)
{
    assert(mutex->posix.allocated == GLX_TRUE);
    pthread_mutex_lock(&mutex->posix.handle);
}

void _glxPlatformUnlockMutex(_GLXmutex* mutex)
{
    assert(mutex->posix.allocated == GLX_TRUE);
    pthread_mutex_unlock(&mutex->posix.handle);
}

#endif // GLX_BUILD_POSIX_THREAD

