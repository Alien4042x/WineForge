/*
 * Private PE companions use the Wine runtime root, never the GPTK mount.
 * WineForge-Internal: truevsync.
 *
 * Copyright (C) 2026 Radim Vesely for Hedera
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

static const char *hedera_present_name( const WCHAR *name )
{
    if (!ntdll_wcsicmp( name, u"hedera-dxgi.dll" )) return "hedera-dxgi.dll";
    if (!ntdll_wcsicmp( name, u"hedera-d3d11.dll" )) return "hedera-d3d11.dll";
    return NULL;
}

static NTSTATUS hedera_present_path( const char *file, USHORT machine, char **path )
{
    const char *dir = "aarch64-windows";

    if (!d3dmetal_selected || machine != IMAGE_FILE_MACHINE_ARM64EC ||
        !graphics_root || build_dir || !dll_paths || !dll_paths[0] || launcher_flags ||
        !runtime_file_readable( dll_paths[0], dir, "hedera-dxgi.dll" ) ||
        !runtime_file_readable( dll_paths[0], dir, file )) return STATUS_DLL_NOT_FOUND;
    if (asprintf( path, "%s/%s/%s", dll_paths[0], dir, file ) < 0) return STATUS_NO_MEMORY;
    return STATUS_SUCCESS;
}
