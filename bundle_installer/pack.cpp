// Build-time tool: pack.exe <input.dll> <output.bin>  (LZMS via the Windows Compression API)
#include <windows.h>
#include <compressapi.h>
#include <cstdio>
#include <vector>

int wmain(int argc, wchar_t** argv) {
    if (argc != 3) return 1;
    FILE* in = _wfopen(argv[1], L"rb");
    if (!in) { fwprintf(stderr, L"Missing %ls\n", argv[1]); return 1; }
    std::vector<BYTE> src;
    BYTE chunk[65536];
    for (size_t n; (n = fread(chunk, 1, sizeof(chunk), in)) > 0;)
        src.insert(src.end(), chunk, chunk + n);
    fclose(in);

    COMPRESSOR_HANDLE c;
    if (!CreateCompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &c)) return 1;
    std::vector<BYTE> dst(src.size() + src.size() / 8 + 65536);
    SIZE_T used = 0;
    if (!Compress(c, src.data(), src.size(), dst.data(), dst.size(), &used)) return 1;
    CloseCompressor(c);

    FILE* out = _wfopen(argv[2], L"wb");
    if (!out || fwrite(dst.data(), 1, used, out) != used || fclose(out)) return 1;
    wprintf(L"%ls: %zu -> %zu KB\n", argv[1], src.size() / 1024, size_t(used) / 1024);
    return 0;
}
