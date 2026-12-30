#include "core/common.h"
#include <commands/archive.h>
#include <AmberLauncherCore.h>

#include <core/command.h>

#include <ext/miniz.h>

#include <lua.h>
#include <lauxlib.h>

#include <stdlib.h>
#include <errno.h>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#endif

#ifdef _WIN32
#define MKDIR(path, mode) _mkdir(path)
#else
#define MKDIR(path, mode) mkdir(path, mode)
#endif

/* Define the maximum path length */
#define MAX_PATH_LEN 1024

/* Helper function to create directories recursively */
static int 
_CreateDirectories(const char *path) 
{
    char temp[MAX_PATH_LEN];
    size_t len, i;
    int status = 0;

    /* Copy the path to a temporary buffer */
    strncpy(temp, path, sizeof(temp));
    temp[sizeof(temp) - 1] = '\0';

    len = strlen(temp);
    if (len > 0 && temp[len - 1] == '/')
        temp[--len] = '\0';

    for (i = 1; i < len; i++) {
        if (temp[i] == '/') {
            temp[i] = '\0';
            /* Check if the directory exists */
            if (MKDIR(temp, 0755) != 0) {
                if (errno != EEXIST) {
                    perror("mkdir");
                    return -1;
                }
            }
            temp[i] = '/';
        }
    }

    /* Create the final directory */
    if (MKDIR(temp, 0755) != 0) {
        if (errno != EEXIST) {
            perror("mkdir");
            return -1;
        }
    }

    return status;
}

/* Helper function to join two paths */
static void 
_join_paths(const char *path1, const char *path2, char *output, size_t size) 
{
    snprintf(output, size, "%s/%s", path1, path2);
}

static CBOOL
_ExtractArchive(struct AppCore *pApp, const char* sArchivePath, const char* sExtractPath)
{
    int dFileCount;
    int i;
    char file_path[MAX_PATH_LEN];
    mz_zip_archive tZipArchive;
    memset(&tZipArchive, 0, sizeof(tZipArchive));

    /* Initialize the Zip reader */
    if (!mz_zip_reader_init_file(&tZipArchive, sArchivePath, 0)) 
    {
        AmberLauncher_Log(pApp, "[Game] Failed to initialize zip archive: %s\n", sArchivePath);
        return CFALSE;
    }

    /* Get the number of files in the archive */
    dFileCount = mz_zip_reader_get_num_files(&tZipArchive);
    if (dFileCount < 0) 
    {
        AmberLauncher_Log(pApp, "[Game] Failed to get number of files in zip archive.\n");
        mz_zip_reader_end(&tZipArchive);
        return CFALSE;
    }

    /* Iterate through each file in the archive */
    for (i = 0; i < dFileCount; i++) 
    {
        char *last_slash;
        mz_zip_archive_file_stat file_stat;
        if (!mz_zip_reader_file_stat(&tZipArchive, i, &file_stat)) {
            AmberLauncher_Log(pApp, "[Game] Failed to get file stat for index %d.\n", i);
            continue;
        }

        /* Skip directories */
        if (mz_zip_reader_is_file_a_directory(&tZipArchive, i)) 
        {
            /* Construct the full directory path */
            char dir_path[MAX_PATH_LEN];
            _join_paths(sExtractPath, file_stat.m_filename, dir_path, sizeof(dir_path));

            /* Create the directory */
            if (_CreateDirectories(dir_path) != 0) 
            {
                AmberLauncher_Log(pApp, "[Game] Failed to create directory: %s\n", dir_path);
            }

            continue;
        }

        /* Construct the full file path */
        _join_paths(sExtractPath, file_stat.m_filename, file_path, sizeof(file_path));

        /* Extract the directory part from the file path */
        last_slash = strrchr(file_path, '/');
        if (last_slash != NULL) {
            /* Temporarily terminate the string to isolate the directory path */
            *last_slash = '\0';

            /* Create the necessary directories */
            if (_CreateDirectories(file_path) != 0) 
            {
                AmberLauncher_Log(pApp, "[Game] Failed to create directories for: %s\n", file_path);
            }

            /* Restore the slash */
            *last_slash = '/';
        }

        /* Extract the file to the target path */
        if (!mz_zip_reader_extract_to_file(&tZipArchive, i, file_path, 0)) {
            AmberLauncher_Log(pApp, "[Game] Failed to extract file: %s\n", file_path);
        } else {
            AmberLauncher_Log(pApp, "[Game] Extracted: %s\n", file_path);
        }
    }

    /* Close the Zip reader */
    mz_zip_reader_end(&tZipArchive);

    return CTRUE;
}

CAPI CBOOL
SCommand_Callback_Archive(const SCommand* pSelf, const SVar* pArgs, const unsigned int dNumArgs)
{
    const char *zip_filename = "assets/archive2.zip";
    const char *extract_path = "tests/extract";
    CBOOL bResult;

    UNUSED(pSelf);
    UNUSED(pArgs);
    UNUSED(dNumArgs);

    bResult = _ExtractArchive(NULL, zip_filename, extract_path);

    return bResult;
}

CAPI int
LUA_ArchiveExtract(struct lua_State* L)
{
    const char* sZipPath        = luaL_checkstring(L, 1);
    const char* sExtractPath    = luaL_checkstring(L, 2);
    CBOOL bResult;

    bResult = _ExtractArchive(AmberLauncher_LuaAppCore(L), sZipPath, sExtractPath);

    lua_pushboolean(L, bResult);

    return 1;
}

CAPI CBOOL
AmberLauncher_AvailableSpace(const char *path, uint64 *bytes)
{
#ifdef _WIN32
    ULARGE_INTEGER available;
    if (!GetDiskFreeSpaceExA(path, &available, NULL, NULL))
        return CFALSE;
    *bytes = available.QuadPart;
#else
    struct statvfs info;
    if (statvfs(path, &info) != 0)
        return CFALSE;
    *bytes = (uint64)info.f_bavail * info.f_frsize;
#endif
    return CTRUE;
}

CAPI int
LUA_AvailableSpace(struct lua_State* L)
{
    uint64 bytes;
    if (!AmberLauncher_AvailableSpace(luaL_checkstring(L, 1), &bytes))
        return 0;
    lua_pushnumber(L, (lua_Number)bytes);
    return 1;
}

/* Only read the central directory, even for large game archives. */
CAPI int
LUA_ArchiveEntries(struct lua_State* L)
{
    mz_zip_archive zip = {0};
    mz_uint i;
    int count = 0;
    if (!mz_zip_reader_init_file(&zip, luaL_checkstring(L, 1), 0))
        return 0;
    lua_newtable(L);
    for (i = 0; i < mz_zip_reader_get_num_files(&zip); ++i)
    {
        mz_zip_archive_file_stat entry;
        if (!mz_zip_reader_file_stat(&zip, i, &entry))
        {
            mz_zip_reader_end(&zip);
            return 0;
        }
        if (entry.m_is_directory)
            continue;
        lua_createtable(L, 0, 2);
        lua_pushstring(L, entry.m_filename);
        lua_setfield(L, -2, "path");
        lua_pushnumber(L, (lua_Number)entry.m_uncomp_size);
        lua_setfield(L, -2, "size");
        lua_rawseti(L, -2, ++count);
    }
    mz_zip_reader_end(&zip);
    return 1;
}

/* Return the ZIP's file manifest. Stage by ordinal so an entry name is never
 * used as a filesystem path before the installer validates it. */
CAPI int
LUA_ArchiveManifest(struct lua_State* L)
{
    const char *archive = luaL_checkstring(L, 1);
    const char *stage = luaL_checkstring(L, 2);
    mz_zip_archive zip = {0};
    mz_uint i, count = 0;

    if (!mz_zip_reader_init_file(&zip, archive, 0))
        return 0;

    lua_newtable(L);
    for (i = 0; i < mz_zip_reader_get_num_files(&zip); ++i)
    {
        char name[MZ_ZIP_MAX_ARCHIVE_FILENAME_SIZE];
        char path[MAX_PATH_LEN];
        int len;
        mz_uint size = mz_zip_reader_get_filename(&zip, i, NULL, 0);
        if (size < 2 || size > sizeof(name) ||
            mz_zip_reader_get_filename(&zip, i, name, sizeof(name)) != size ||
            strlen(name) + 1 != size)
            goto fail;
        if (mz_zip_reader_is_file_a_directory(&zip, i))
            continue;

        ++count;
        len = snprintf(path, sizeof(path), "%s/%u", stage, count);
        if (len < 0 || (size_t)len >= sizeof(path) ||
            !mz_zip_reader_extract_to_file(&zip, i, path, 0))
            goto fail;
        lua_pushstring(L, name);
        lua_rawseti(L, -2, count);
    }
    mz_zip_reader_end(&zip);
    return 1;

fail:
    mz_zip_reader_end(&zip);
    return 0;
}
