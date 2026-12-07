// botloader: one small DashLaunch plugin that applies per-game bot code from a file.
//
// When any executable finishes loading, it looks for
//     \Device\Harddisk0\Partition1\bots\<TITLEID>_<TIMESTAMP>.bin
// (example: bots\4156081C_4AD7C0EE.bin for WaW MP TU7). No file -> nothing happens.
//
// File layout (big endian):
//   header: 'BOTS' magic, version 1, title id, xex timestamp, record count, total file size
//   record: address, length, original bytes[length], new bytes[length], zero padding to 4 bytes
//
// Safety rules:
//   * the file must match the running title id + timestamp exactly
//   * every record must point at valid memory inside the loaded executable image
//   * every record's original bytes must match memory BEFORE anything is written
//   * if any check fails nothing is written at all
// The new bytes live in the game's own memory, so they disappear when the game closes.
// No heap: one static buffer.

#pragma warning(disable : 4201)
#include <xtl.h>
#include <stdio.h>
#include "xkelib.h"
#include "detour.h"

extern "C" BOOL NTAPI MmIsAddressValid(PVOID Address);

namespace
{
const DWORD XEXP_FINISH_EXECUTABLE_LOAD_RETAIL = 0x8007AF68;
const DWORD BOTS_MAGIC = 0x424F5453; // 'BOTS'
const DWORD BOTS_VERSION = 1;
const DWORD MAX_FILE = 0x40000;

Detour g_load_detour;
BYTE g_buf[MAX_FILE];

DWORD Be32(const BYTE *p)
{
    return ((DWORD)p[0] << 24) | ((DWORD)p[1] << 16) | ((DWORD)p[2] << 8) | (DWORD)p[3];
}

DWORD CurrentTitleId()
{
    PXEX_EXECUTION_ID id = NULL;
    if (XamGetExecutionId(&id) == 0 && id != NULL)
        return id->TitleID;
    return XamGetCurrentTitleId();
}

bool MountHdd()
{
    const char *link_path = KeGetCurrentProcessType() == PROC_TYPE_SYSTEM ? "\\System??\\bots:" : "\\??\\bots:";
    STRING link = {0};
    STRING device = {0};
    RtlInitAnsiString(&link, link_path);
    RtlInitAnsiString(&device, "\\Device\\Harddisk0\\Partition1\\");
    ObDeleteSymbolicLink(&link);
    return NT_SUCCESS(ObCreateSymbolicLink(&link, &device));
}

// Reads the whole file into g_buf. Returns size, 0 if missing/too big/unreadable.
DWORD ReadBotsFile(const char *path)
{
    const DWORD attrs = GetFileAttributesA(path);
    if (attrs == (DWORD)-1 || (attrs & FILE_ATTRIBUTE_DIRECTORY))
        return 0;
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return 0;
    DWORD size = GetFileSize(f, NULL);
    DWORD got = 0;
    if (size == (DWORD)-1 || size < 24 || size > MAX_FILE || !ReadFile(f, g_buf, size, &got, NULL) || got != size)
        size = 0;
    CloseHandle(f);
    return size;
}

bool InImage(DWORD addr, DWORD len, DWORD lo, DWORD hi)
{
    return len != 0 && addr >= lo && addr < hi && len <= hi - addr && MmIsAddressValid((PVOID)addr) &&
           MmIsAddressValid((PVOID)(addr + len - 1));
}

// Pass 1 (write == false): check everything. Pass 2 (write == true): apply.
bool WalkRecords(DWORD size, DWORD count, DWORD lo, DWORD hi, bool write, DWORD *bytes)
{
    DWORD pos = 24;
    *bytes = 0;
    for (DWORD i = 0; i < count; i++)
    {
        if (pos + 8 > size)
            return false;
        const DWORD addr = Be32(g_buf + pos);
        const DWORD len = Be32(g_buf + pos + 4);
        pos += 8;
        if (len > size || pos + 2 * len > size)
            return false;
        const BYTE *orig = g_buf + pos;
        const BYTE *repl = g_buf + pos + len;
        if (!write)
        {
            if (!InImage(addr, len, lo, hi))
            {
                DbgPrint("[botloader] record %u address %08X+%X outside the image\n", i, addr, len);
                return false;
            }
            if (memcmp((const void *)addr, orig, len) != 0)
            {
                DbgPrint("[botloader] record %u at %08X: game bytes differ from the file\n", i, addr);
                return false;
            }
        }
        else
        {
            memcpy((void *)addr, repl, len);
        }
        *bytes += len;
        pos += (2 * len + 3) & ~3u;
    }
    return pos == size;
}

void ApplyForTitle(PLDR_DATA_TABLE_ENTRY module)
{
    if (module == NULL || !MmIsAddressValid(module))
        return;
    const DWORD title = CurrentTitleId();
    const DWORD stamp = module->TimeDateStamp;
    char path[96];
    _snprintf(path, sizeof(path) - 1, "bots:\\bots\\%08X_%08X.bin", title, stamp);
    path[sizeof(path) - 1] = 0;

    if (!MountHdd())
        return;
    const DWORD size = ReadBotsFile(path);
    if (size == 0)
        return; // no bot file for this game
    DbgPrint("[botloader] %s (%u bytes)\n", path, size);

    if (Be32(g_buf) != BOTS_MAGIC || Be32(g_buf + 4) != BOTS_VERSION || Be32(g_buf + 8) != title ||
        Be32(g_buf + 12) != stamp || Be32(g_buf + 20) != size)
    {
        DbgPrint("[botloader] header does not match this game, nothing applied\n");
        return;
    }
    const DWORD count = Be32(g_buf + 16);
    const DWORD lo = (DWORD)module->ImageBase;
    const DWORD hi = lo + module->SizeOfFullImage;
    DWORD bytes = 0;
    if (!WalkRecords(size, count, lo, hi, false, &bytes))
    {
        DbgPrint("[botloader] check failed, nothing applied\n");
        return;
    }
    WalkRecords(size, count, lo, hi, true, &bytes);
    DbgPrint("[botloader] applied %u records, %u bytes\n", count, bytes);
}

void XexpFinishExecutableLoad_Hook(PLDR_DATA_TABLE_ENTRY module, const char *commandLine)
{
    g_load_detour.GetOriginal<XexpFinishExecutableLoad_t>()(module, commandLine);
    ApplyForTitle(module);
}
} // namespace

BOOL APIENTRY DllMain(HANDLE hModule, DWORD reason, LPVOID reserved)
{
    UNREFERENCED_PARAMETER(hModule);
    UNREFERENCED_PARAMETER(reserved);
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_load_detour = Detour((void *)XEXP_FINISH_EXECUTABLE_LOAD_RETAIL, XexpFinishExecutableLoad_Hook);
        if (!g_load_detour.Install())
            DbgPrint("[botloader] could not hook the executable loader\n");
        else
            DbgPrint("[botloader] ready\n");
    }
    return TRUE;
}
