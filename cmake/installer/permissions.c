/* Setup runs this embedded helper once under UAC. Only the original installer */
/* user's SID receives access, even when a different administrator approves. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <aclapi.h>
#include <shellapi.h>
#include <stdlib.h>

static DWORD InstallerUser(DWORD pid, PTOKEN_USER *user)
{
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    HANDLE token;
    DWORD size = 0, error = ERROR_SUCCESS;

    if (!process)
        return GetLastError();
    if (!OpenProcessToken(process, TOKEN_QUERY, &token))
        error = GetLastError();
    CloseHandle(process);
    if (error != ERROR_SUCCESS)
        return error;

    GetTokenInformation(token, TokenUser, NULL, 0, &size);
    *user = LocalAlloc(LPTR, size);
    if (!*user)
        error = ERROR_OUTOFMEMORY;
    else if (!GetTokenInformation(token, TokenUser, *user, size, &size))
        error = GetLastError();
    CloseHandle(token);
    return error;
}

static DWORD CreateInstallFolder(LPCWSTR path, PSID sid)
{
    /* Never change permissions on an existing directory or its children. */
    /* Give the new directory an explicit user ACE plus inherited parent ACLs. */
    SECURITY_DESCRIPTOR descriptor;
    SECURITY_ATTRIBUTES attributes = {sizeof(attributes), NULL, FALSE};
    EXPLICIT_ACCESSW entry = {0};
    PACL acl = NULL;
    DWORD error;

    attributes.lpSecurityDescriptor = &descriptor;
    entry.grfAccessPermissions = FILE_GENERIC_READ | FILE_GENERIC_WRITE | FILE_GENERIC_EXECUTE | DELETE;
    entry.grfAccessMode = GRANT_ACCESS;
    entry.grfInheritance = SUB_CONTAINERS_AND_OBJECTS_INHERIT;
    BuildTrusteeWithSidW(&entry.Trustee, sid);
    error = SetEntriesInAclW(1, &entry, NULL, &acl);
    if (error != ERROR_SUCCESS)
        return error;
    if (!InitializeSecurityDescriptor(&descriptor, SECURITY_DESCRIPTOR_REVISION) ||
        !SetSecurityDescriptorDacl(&descriptor, TRUE, acl, FALSE) ||
        !CreateDirectoryW(path, &attributes))
        error = GetLastError();
    LocalFree(acl);
    return error;
}

static DWORD GrantGameSettings(PSID sid)
{
    HKEY key;
    PACL current = NULL, updated = NULL;
    PSECURITY_DESCRIPTOR descriptor = NULL;
    EXPLICIT_ACCESSW entry = {0};
    DWORD error = RegCreateKeyExW(HKEY_LOCAL_MACHINE,
        L"Software\\New World Computing\\Might and Magic VII\\1.0", 0, NULL, 0,
        READ_CONTROL | WRITE_DAC | KEY_WOW64_32KEY, NULL, &key, NULL);
    if (error != ERROR_SUCCESS)
        return error;

    error = GetSecurityInfo(key, SE_REGISTRY_KEY, DACL_SECURITY_INFORMATION,
        NULL, NULL, &current, NULL, &descriptor);
    if (error == ERROR_SUCCESS && current)
    {
        entry.grfAccessPermissions = KEY_QUERY_VALUE | KEY_SET_VALUE;
        entry.grfAccessMode = GRANT_ACCESS;
        BuildTrusteeWithSidW(&entry.Trustee, sid);
        error = SetEntriesInAclW(1, &entry, current, &updated);
        if (error == ERROR_SUCCESS)
            error = SetSecurityInfo(key, SE_REGISTRY_KEY, DACL_SECURITY_INFORMATION,
                NULL, NULL, updated, NULL);
    }
    LocalFree(updated);
    LocalFree(descriptor);
    RegCloseKey(key);
    return error;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command, int show)
{
    int argc;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    PTOKEN_USER user = NULL;
    DWORD error = ERROR_INVALID_PARAMETER;
    (void)instance;
    (void)previous;
    (void)command;
    (void)show;

    if (argv && (argc == 2 || argc == 3))
    {
        error = InstallerUser(wcstoul(argv[1], NULL, 10), &user);
        if (error == ERROR_SUCCESS && argc == 3)
            error = CreateInstallFolder(argv[2], user->User.Sid);
        if (error == ERROR_SUCCESS)
            error = GrantGameSettings(user->User.Sid);
    }
    LocalFree(user);
    LocalFree(argv);
    return (int)error;
}
