/*
 * WineForge-Internal: hedera-arm-engine-signature.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#if 0
#pragma makedep unix
#endif

#include "config.h"
#include "hedera_signature.h"

#if defined(__APPLE__) && defined(__aarch64__) && defined(HEDERA_RELEASE_ENGINE)
#include <CoreFoundation/CoreFoundation.h>
#include <Security/SecCode.h>
#include <Security/SecRequirement.h>
#include <Security/SecStaticCode.h>
#include <Security/SecTask.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static bool verify_hedera_resource( SecStaticCodeRef host, const char *path, size_t contents_offset )
{
    CFDataRef contents;
    CFStringRef relative_path;
    struct stat st;
    void *view = MAP_FAILED;
    int fd = open( path, O_RDONLY | O_NOFOLLOW );
    bool valid = false;

    if (fd == -1) return false;
    if (!fstat( fd, &st ) && S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size <= LONG_MAX)
        view = mmap( NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0 );
    close( fd );
    if (view == MAP_FAILED) return false;

    if ((relative_path = CFStringCreateWithFileSystemRepresentation( NULL, path + contents_offset )))
    {
        if ((contents = CFDataCreateWithBytesNoCopy( NULL, view, st.st_size, kCFAllocatorNull )))
        {
            valid = !SecCodeValidateFileResource( host, relative_path, contents, kSecCSDefaultFlags );
            CFRelease( contents );
        }
        CFRelease( relative_path );
    }
    munmap( view, st.st_size );
    return valid;
}

static bool verify_hedera_bundle( const char *executable, const char *ntdll, size_t bundle_length,
                                  CFTypeRef team, SecRequirementRef requirement )
{
    size_t contents_offset = bundle_length + sizeof("/Contents/") - 1;
    CFDictionaryRef info = NULL;
    SecStaticCodeRef host = NULL;
    CFTypeRef host_team, identifier;
    CFURLRef url;
    bool valid = false;

    url = CFURLCreateFromFileSystemRepresentation( NULL, (const UInt8 *)ntdll, bundle_length, true );
    if (!url) return false;
    if (SecStaticCodeCreateWithPath( url, kSecCSDefaultFlags, &host ) ||
        SecStaticCodeCheckValidity( host, kSecCSStrictValidate | kSecCSDoNotValidateResources, requirement ) ||
        SecCodeCopySigningInformation( host, kSecCSSigningInformation, &info )) goto done;

    host_team = CFDictionaryGetValue( info, kSecCodeInfoTeamIdentifier );
    identifier = CFDictionaryGetValue( info, kSecCodeInfoIdentifier );
    if (!host_team || !CFEqual( host_team, team ) || !identifier || !CFEqual( identifier, CFSTR("com.hedera") ))
        goto done;

    /* Check the engine's membership in the signed resource seal without scanning the entire app. */
    valid = verify_hedera_resource( host, executable, contents_offset ) &&
            verify_hedera_resource( host, ntdll, contents_offset );

done:
    if (info) CFRelease( info );
    if (host) CFRelease( host );
    CFRelease( url );
    return valid;
}

static bool verify_hedera_host( const char *executable, const char *ntdll_dir,
                                CFTypeRef team, SecRequirementRef requirement )
{
    static const char resources[] = "/Contents/Resources/";
    char ntdll[PATH_MAX];
    const char *root;
    int length;

    length = snprintf( ntdll, sizeof(ntdll), "%s/ntdll.so", ntdll_dir );
    if (length < 0 || (size_t)length >= sizeof(ntdll)) return false;

    /* Both loaded files must be resources of the same signed application. */
    for (root = ntdll; (root = strstr( root, resources )); ++root)
    {
        size_t bundle_length = root - ntdll;
        if (bundle_length && !strncmp( executable, ntdll, bundle_length + sizeof(resources) - 1 ) &&
            verify_hedera_bundle( executable, ntdll, bundle_length, team, requirement )) return true;
    }
    return false;
}

static bool has_managed_architecture_support(void)
{
    SecTaskRef task = SecTaskCreateFromSelf( NULL );
    CFTypeRef value;
    bool supported;

    if (!task) return false;
    value = SecTaskCopyValueForEntitlement( task, CFSTR("com.apple.developer.cross-architecture-support"), NULL );
    supported = value == kCFBooleanTrue;
    if (value) CFRelease( value );
    CFRelease( task );
    return supported;
}

bool verify_hedera_arm_runtime( const char *loader_path, const char *ntdll_dir )
{
    SecRequirementRef requirement = NULL;
    SecCodeRef self = NULL;
    SecStaticCodeRef loader = NULL;
    CFDictionaryRef info = NULL, plist;
    CFTypeRef mode, team;
    CFURLRef executable_url;
    UInt8 executable_path[PATH_MAX];
    char executable[PATH_MAX], expected[PATH_MAX];
    bool valid = false;

    if (SecRequirementCreateWithString( CFSTR("anchor apple generic and "
                                              "certificate 1[field.1.2.840.113635.100.6.2.6] exists and "
                                              "certificate leaf[field.1.2.840.113635.100.6.1.13] exists"),
                                        kSecCSDefaultFlags, &requirement ) ||
        SecCodeCopySelf( kSecCSDefaultFlags, &self ) ||
        SecCodeCheckValidity( self, kSecCSDefaultFlags, requirement ) ||
        SecCodeCopyStaticCode( self, kSecCSDefaultFlags, &loader ) ||
        SecStaticCodeCheckValidity( loader, kSecCSStrictValidate, requirement ) ||
        SecCodeCopySigningInformation( loader, kSecCSSigningInformation, &info )) goto done;

    executable_url = CFDictionaryGetValue( info, kSecCodeInfoMainExecutable );
    team = CFDictionaryGetValue( info, kSecCodeInfoTeamIdentifier );
    plist = CFDictionaryGetValue( info, kSecCodeInfoPList );
    if (!executable_url || !team || !plist ||
        !CFURLGetFileSystemRepresentation( executable_url, true, executable_path, sizeof(executable_path) ) ||
        !realpath( (const char *)executable_path, executable ) || !realpath( loader_path, expected ) ||
        strcmp( executable, expected )) goto done;

    mode = CFDictionaryGetValue( plist, CFSTR("HederaEngineMode") );
    if (!mode || CFEqual( mode, CFSTR("bundled") ))
        valid = verify_hedera_host( executable, ntdll_dir, team, requirement );
    else if (CFEqual( mode, CFSTR("standalone") )) valid = has_managed_architecture_support();

done:
    if (info) CFRelease( info );
    if (loader) CFRelease( loader );
    if (self) CFRelease( self );
    if (requirement) CFRelease( requirement );
    return valid;
}
#endif
