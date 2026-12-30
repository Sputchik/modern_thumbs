#include <windows.h>
#include <shlobj.h>
#include <compressapi.h>
#include <string>
#include <vector>
using std::wstring;

static const wchar_t* const TITLE = L"Image Thumbnail Providers";

struct Provider {
    int res;
    const wchar_t* file;
    const wchar_t* clsid;
    const wchar_t* name;
    const wchar_t* ext[2];
};

static const Provider PROVIDERS[] = {
    { 101, L"AvifThumb.dll", L"{B7A41C69-7788-4660-84E3-8E50C0A1B2C1}", L"AVIF Thumbnail Provider",    { L".avif", nullptr } },
    { 102, L"HEICThumb.dll", L"{B7A41C69-7788-4660-84E3-8E50C0A1B2C2}", L"HEIC Thumbnail Provider",    { L".heic", L".heif" } },
    { 103, L"JxlThumb.dll",  L"{B7A41C69-7788-4660-84E3-8E50C0A1B2C3}", L"JPEG XL Thumbnail Provider", { L".jxl", nullptr } },
    { 104, L"WebpThumb.dll",  L"{B7A41C69-7788-4660-84E3-8E50C0A1B2C4}", L"WebP Thumbnail Provider", { L".webp", nullptr } },
};

static int Fail(const wchar_t* what) {
    MessageBoxW(nullptr, what, TITLE, MB_ICONERROR);
    return 1;
}

static bool SetStr(HKEY root, const wstring& key, const wchar_t* name, const wstring& v) {
    return RegSetKeyValueW(root, key.c_str(), name, REG_SZ, v.c_str(),
                           DWORD((v.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

static wstring GetStr(HKEY root, const wchar_t* key, const wchar_t* name) {
    wchar_t buf[512];
    DWORD size = sizeof(buf);
    if (RegGetValueW(root, key, name, RRF_RT_REG_SZ, nullptr, buf, &size) != ERROR_SUCCESS)
        return L"";
    return buf;
}

// Stops Explorer drawing the viewer app's icon over thumbnails
static void NoOverlay(const wstring& key) {
    HKEY h;
    if (key.empty() || RegOpenKeyExW(HKEY_CLASSES_ROOT, key.c_str(), 0, KEY_READ, &h) != ERROR_SUCCESS)
        return;
    RegCloseKey(h);
    SetStr(HKEY_CLASSES_ROOT, key, L"TypeOverlay", L"");
}

static void Run(const wstring& exe, const wchar_t* args) {
    wstring cmd = L"\"" + exe + L"\" " + args;
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = {};
    if (CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                       nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 10000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

// Writes the embedded DLL. A loaded DLL can't be overwritten, but it can be renamed.
static bool Unpack(int id, std::vector<BYTE>& out) {
    HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!res) return false;
    void* packed = LockResource(LoadResource(nullptr, res));
    DWORD packedSize = SizeofResource(nullptr, res);

    DECOMPRESSOR_HANDLE d;
    if (!CreateDecompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &d)) return false;
    SIZE_T size = 0;
    Decompress(d, packed, packedSize, nullptr, 0, &size);  // query the unpacked size
    out.resize(size);
    bool ok = size && Decompress(d, packed, packedSize, out.data(), out.size(), &size);
    CloseDecompressor(d);
    return ok;
}

static bool InstallDll(int id, const wstring& target) {
    std::vector<BYTE> data;
    if (!Unpack(id, data)) return false;
    DWORD size = DWORD(data.size()), written = 0;

    wstring fresh = target + L".new";
    HANDLE f = CreateFileW(fresh.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    bool ok = WriteFile(f, data.data(), size, &written, nullptr) && written == size;
    CloseHandle(f);

    wstring old = target + L"." + std::to_wstring(GetTickCount64()) + L".old";
    bool had = ok && MoveFileExW(target.c_str(), old.c_str(), 0);
    ok = ok && MoveFileExW(fresh.c_str(), target.c_str(), 0);
    if (!ok) {
        if (had) MoveFileExW(old.c_str(), target.c_str(), 0);
        DeleteFileW(fresh.c_str());
    } else if (had && !DeleteFileW(old.c_str())) {
        MoveFileExW(old.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
    }
    return ok;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    wchar_t sys[MAX_PATH], win[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    GetWindowsDirectoryW(win, MAX_PATH);
    const wstring taskkill = wstring(sys) + L"\\taskkill.exe";
    const wstring userKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\";

    Run(taskkill, L"/f /im dllhost.exe");
    wstring failed;
    for (const Provider& p : PROVIDERS) {
        const wstring dll = wstring(sys) + L"\\" + p.file;
        const wstring base = wstring(L"Software\\Classes\\CLSID\\") + p.clsid;
        const wstring inproc = base + L"\\InprocServer32";
        bool ok = InstallDll(p.res, dll)
               && SetStr(HKEY_LOCAL_MACHINE, base, nullptr, p.name)
               && SetStr(HKEY_LOCAL_MACHINE, inproc, nullptr, dll)
               && SetStr(HKEY_LOCAL_MACHINE, inproc, L"ThreadingModel", L"Both");
        for (const wchar_t* ext : p.ext) {
            if (!ok || !ext) continue;
            const wstring assoc = wstring(L"SystemFileAssociations\\") + ext;
            ok = SetStr(HKEY_LOCAL_MACHINE,
                        L"Software\\Classes\\" + assoc + L"\\ShellEx\\{e357fccd-a995-4576-b01f-234630154e96}",
                        nullptr, p.clsid);
            NoOverlay(GetStr(HKEY_CURRENT_USER, (userKey + ext + L"\\UserChoice").c_str(), L"ProgId"));
            NoOverlay(GetStr(HKEY_CLASSES_ROOT, ext, nullptr));
            NoOverlay(ext);
            NoOverlay(assoc);
        }
        if (!ok) failed += wstring(L"\n") + p.name;
    }

    Run(taskkill, L"/f /im explorer.exe");
    Sleep(2000);
    // Windows normally restarts the shell itself (unelevated); start it only if it didn't
    if (!GetShellWindow()) Run(wstring(sys) + L"\\cmd.exe", L"/c start explorer.exe");
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);

    if (!failed.empty()) return Fail((L"Failed to install:" + failed).c_str());
    MessageBoxW(nullptr, L"AVIF, HEIC and JPEG XL providers installed for all users. Enjoy >/<", TITLE, MB_ICONINFORMATION);
    return 0;
}
