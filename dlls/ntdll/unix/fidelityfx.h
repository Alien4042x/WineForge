/* WineForge-Internal: arm64/fidelityfx-providers-v1.
 * Resolve only the requested mode here. The original provider need not
 * exist until a game actually loads its own DLL. */

unsigned int wineforge_fidelityfx_mode;

static BOOL fidelityfx_path( const WCHAR *path )
{
    const WCHAR *p, *start;

    if (!((*path >= 'A' && *path <= 'Z') || (*path >= 'a' && *path <= 'z')) ||
        path[1] != ':' || path[2] != '\\') return FALSE;
    for (p = start = path + 3; ; p++)
    {
        if (!*p || *p == '\\')
        {
            if (start == p || p[-1] == '.' || p[-1] == ' ') return FALSE;
            if (!*p) return TRUE;
            start = p + 1;
        }
        else if (*p < ' ' || *p == ':' || *p == '/' || *p == '|' || *p == '*' || *p == '?') return FALSE;
    }
}

static BOOL fidelityfx_game( const WCHAR *path )
{
    static const WCHAR *const excluded[] =
    {
        u"steam.exe", u"steamservice.exe", u"steamwebhelper.exe", u"gameoverlayui.exe",
        u"gameoverlayui64.exe", u"iscriptevaluator.exe", u"msiexec.exe", u"rundll32.exe",
        u"cmd.exe", u"start.exe", u"explorer.exe", u"upc.exe", u"uplay.exe",
        u"ubisoftconnect.exe", u"eadesktop.exe", u"origin.exe", u"socialclubhelper.exe",
        u"services.exe", u"winedevice.exe", u"wineboot.exe", u"conhost.exe", u"winecfg.exe",
        u"svchost.exe", u"plugplay.exe", u"rpcss.exe", u"taskhost.exe", u"reg.exe",
        u"regedit.exe", u"regsvr32.exe", u"winebrowser.exe", u"powershell.exe", u"werfault.exe",
        u"battle.net.exe", u"agent.exe", u"eabackgroundservice.exe", u"ealink.exe",
        u"galaxyclient.exe", u"galaxyclientservice.exe", u"galaxycommunication.exe",
        u"uplaywebcore.exe", u"steamerrorreporter64.exe", u"gamebar.exe", u"notproton.exe"
    };
    static const WCHAR *const tools[] =
    {
        u"launcher", u"helper", u"webview", u"overlay", u"steamerrorreporter", u"crashreport",
        u"setup", u"install", u"unins", u"vcredist", u"vc_redist", u"prereq",
        u"redist", u"updater", u"easyanticheat", u"crashpad", u"crashhandler", u"battle.net", u"epicweb"
    };
    static const WCHAR *const folders[] =
    {
        u"_commonredist\\", u"redist\\", u"redistributables\\", u"prerequisites\\",
        u"prereq\\", u"installers\\", u"support\\"
    };
    const WCHAR *p, *name = path;
    size_t i, len;

    while ((p = wcschr( name, '\\' )))
    {
        for (i = 0; i < ARRAY_SIZE(folders); ++i)
            if (!wcsnicmp( name, folders[i], wcslen( folders[i] ) )) return FALSE;
        name = p + 1;
    }
    len = wcslen( name );
    if (len <= 4 || wcsicmp( name + len - 4, u".exe" )) return FALSE;
    for (i = 0; i < ARRAY_SIZE(excluded); ++i)
        if (!wcsicmp( name, excluded[i] )) return FALSE;
    for (p = name; *p; ++p)
        for (i = 0; i < ARRAY_SIZE(tools); ++i)
            if (!wcsnicmp( p, tools[i], wcslen( tools[i] ) )) return FALSE;
    return TRUE;
}

static BOOL fidelityfx_id( const WCHAR *id )
{
    UINT64 value = 0;
    if (!*id || (*id == '0' && id[1])) return FALSE;
    for (; *id; ++id)
    {
        if (*id < '0' || *id > '9') return FALSE;
        if ((value = value * 10 + *id - '0') > 0xffffffff) return FALSE;
    }
    return TRUE;
}

/* The first record sets the bottle default. Validate the entire table
 * before accepting any match, including records for unrelated games. */
static unsigned int fidelityfx_profile( WCHAR *table, const WCHAR *appid, const WCHAR *image )
{
    WCHAR *line, *next, *dir, *mode;
    size_t len, longest = 0;
    unsigned int result = 0;
    BOOL conflict = FALSE;

    if (!table || wcslen( table ) > 32766) return 0;
    for (line = table; line; line = next)
    {
        if ((next = wcschr( line, '\n' ))) *next++ = 0;
        if (!(dir = wcschr( line, '|' ))) return 0;
        *dir++ = 0;
        if (!(mode = wcschr( dir, '|' ))) return 0;
        *mode++ = 0;
        if (*mode < '0' || *mode > '2' || mode[1]) return 0;
        if (line == table)
        {
            if (wcscmp( line, u"0" ) || wcscmp( dir, u"*" )) return 0;
            result = *mode - '0';
            continue;
        }
        if (!fidelityfx_id( line ) || !fidelityfx_path( dir )) return 0;
        if (*line != '0' && (!appid || wcscmp( appid, line ))) continue;
        len = wcslen( dir );
        if (len < longest || wcsnicmp( image, dir, len ) || image[len] != '\\') continue;
        if (len == longest) conflict |= result != (unsigned int)(*mode - '0');
        else
        {
            longest = len;
            result = *mode - '0';
            conflict = FALSE;
        }
    }
    return conflict ? 0 : result;
}

static const WCHAR *fidelityfx_value( WCHAR *env, SIZE_T length, const WCHAR *key )
{
    size_t n = wcslen( key );
    const WCHAR *str = find_env_var( env, length, key, n );
    return str ? str + n + 1 : NULL;
}

static BOOL fidelityfx_d3dmetal( WCHAR *env, SIZE_T length )
{
    const WCHAR *backend = fidelityfx_value( env, length, u"GRAPHICS_BACKEND" );

    if (!backend || !*backend) backend = fidelityfx_value( env, length, u"ACTIVE_GRAPHICS_BACKEND" );
    return backend && !wcscmp( backend, u"d3dmetal" );
}

static void init_fidelityfx( const UNICODE_STRING *nt_name, WCHAR **env, SIZE_T *pos, SIZE_T *size )
{
    static const WCHAR key[] = u"HEDERA_FSR4_PROFILES_V1";
    static const WCHAR automatic[] = u"HEDERA_FSR4_AUTOMATIC";
    static const WCHAR carry[] = u"HEDERA_FSR4_INHERITED";
    static const WCHAR fsr[] = u"Enabled_Metal_FSR4", fg[] = u"Enabled_Metal_FG";
    static const WCHAR upgrade[] = u"METAL_FSR4_UPGRADE31";
    SIZE_T length = *pos - 1, len = nt_name->Length / sizeof(WCHAR);
    const WCHAR *table = fidelityfx_value( *env, length, key );
    const WCHAR *inherited = fidelityfx_value( *env, length, carry );
    const WCHAR *value, *appid, *path;
    WCHAR *image, *copy;
    unsigned int requested = 0;
    BOOL managed = table || (inherited && !wcscmp( inherited, u"P" ));

    wineforge_fidelityfx_mode = 0;
    if (!managed)
    {
        /* Earlier launchers already staged the original and set overrides. */
        const WCHAR *upscale = fidelityfx_value( *env, length, fsr );
        const WCHAR *framegen = fidelityfx_value( *env, length, fg );

        if (upscale && !wcscmp( upscale, u"1" ))
            requested = framegen && !wcscmp( framegen, u"1" ) ? 2 : 1;
        else if (framegen && !wcscmp( framegen, u"1" ))
            requested = 3;  /* manual FG only, never a profile value */
        else if (!upscale && !framegen && inherited && *inherited >= '1' && *inherited <= '3' && !inherited[1])
            requested = *inherited - '0';
        if (!requested) goto done;
        value = fidelityfx_value( *env, length, u"METAL_FSR4_ORIGINAL_LOADER" );
        if (value && *value) goto done;
        value = fidelityfx_value( *env, length, u"METAL_FSR4_ORIGINAL_LOADER_MAP" );
        if (value && *value) goto done;
    }

    if ((!managed || table) && !is_prefix_bootstrap && is_arm64ec() && len &&
        !(nt_name->Length % sizeof(WCHAR)) && fidelityfx_d3dmetal( *env, length ) &&
        (image = malloc( (len + 1) * sizeof(WCHAR) )))
    {
        memcpy( image, nt_name->Buffer, nt_name->Length );
        image[len] = 0;
        path = !wcsncmp( image, u"\\??\\", 4 ) ? image + 4 : image;
        if (wcslen( image ) == len && fidelityfx_path( path ) && fidelityfx_game( path ))
        {
            if (!table) wineforge_fidelityfx_mode = requested;
            else if (wcslen( table ) <= 32766 && (copy = get_env_var( *env, length, key, ARRAY_SIZE(key) - 1 )))
            {
                appid = fidelityfx_value( *env, length, u"SteamAppId" );
                wineforge_fidelityfx_mode = fidelityfx_profile( copy, appid, path );
                free( copy );
            }
        }
        free( image );
    }

    /* Keep a manual request across an intermediary without activating its
     * PE-side FG proxy. A profile-derived flag must never become manual. */
    value = wineforge_fidelityfx_mode ? (managed ? u"P" : NULL) :
            requested ? (requested == 3 ? u"3" : requested == 2 ? u"2" : u"1") : NULL;
    set_env_var( env, &length, size, carry, ARRAY_SIZE(carry) - 1, value );
    value = wineforge_fidelityfx_mode == 3 ? u"0" : wineforge_fidelityfx_mode ? u"1" : NULL;
    set_env_var( env, &length, size, fsr, ARRAY_SIZE(fsr) - 1, value );
    set_env_var( env, &length, size, fg, ARRAY_SIZE(fg) - 1, wineforge_fidelityfx_mode >= 2 ? u"1" : NULL );
    if (managed || (wineforge_fidelityfx_mode && wineforge_fidelityfx_mode != 3 && !fidelityfx_value( *env, length, upgrade )))
        set_env_var( env, &length, size, upgrade, ARRAY_SIZE(upgrade) - 1, wineforge_fidelityfx_mode ? u"1" : NULL );
done:
    if (wineforge_fidelityfx_mode || fidelityfx_value( *env, length, automatic ))
        set_env_var( env, &length, size, automatic, ARRAY_SIZE(automatic) - 1, wineforge_fidelityfx_mode ? u"1" : NULL );
    (*env)[length] = 0;
    *pos = length + 1;
}
