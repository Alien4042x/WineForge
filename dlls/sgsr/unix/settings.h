/* Included by ntdll/unix/env.c after both startup paths have built the environment. */
#include "sgsr.h"

int wineforge_sgsr_mode;

static const WCHAR *sgsr_value( const RTL_USER_PROCESS_PARAMETERS *params, const WCHAR *key )
{
    SIZE_T length = wcslen( key );
    const WCHAR *var = find_env_var( params->Environment, params->EnvironmentSize / sizeof(WCHAR),
                                     key, length );
    return var ? var + length + 1 : NULL;
}

static void init_sgsr( const RTL_USER_PROCESS_PARAMETERS *params )
{
    const WCHAR *value;

    wineforge_sgsr_mode = 0;
    if (is_prefix_bootstrap || !is_arm64ec() || (main_image_info.ImageCharacteristics & IMAGE_FILE_DLL))
        return;
    value = sgsr_value( params, u"Enabled_Metal_SGSR" );
    /* Only an absent override can inherit the prefix setting. */
    wineforge_sgsr_mode = value ? !wcscmp( value, u"1" ) : -1;
}
