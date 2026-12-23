#include <windows.h>
#include <iostream>
#include <string>
#include <vector>
#include <fstream>
#include "../common/Guids.h"
#include "../common/ComModule.h"

// Reversible HKCU-only registration test utility. DOES NOT RUN AUTOMATICALLY.
// Requires explicit typed confirmation. No HKLM. No admin.

struct Entry { std::wstring key; std::wstring name; std::wstring value; };

static std::wstring Guid(REFGUID g) { return reborn::com::GuidToString(g); }

static std::vector<Entry> Planned(const std::wstring& dll, const GUID& clsid, const wchar_t* name, bool bho) {
    std::wstring cls = Guid(clsid);
    std::vector<Entry> e;
    e.push_back({L"HKCU\\Software\\Classes\\CLSID\\" + cls, L"(default)", name});
    e.push_back({L"HKCU\\Software\\Classes\\CLSID\\" + cls + L"\\InprocServer32", L"(default)", dll});
    e.push_back({L"HKCU\\Software\\Classes\\CLSID\\" + cls + L"\\InprocServer32", L"ThreadingModel", L"Apartment"});
    if (bho) e.push_back({L"HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Browser Helper Objects\\" + cls, L"(default)", name});
    return e;
}

static void Print(const std::vector<Entry>& e) {
    for (auto& x : e) std::wcout << x.key << L" | " << x.name << L" = " << x.value << L"\n";
}

int wmain(int argc, wchar_t** argv) {
    std::wcout << L"IE Reborn Phase73 HKCU registration TEST utility (reversible).\n";
    std::wcout << L"NO HKLM. NO ADMIN. NO MACHINE-WIDE CHANGES.\n\n";
    if (argc < 4) {
        std::wcout << L"Usage:\n  Phase73RegTest.exe plan <bho|docobj> <full-path-to-dll>\n  Phase73RegTest.exe apply <bho|docobj> <full-path-to-dll>\n  Phase73RegTest.exe cleanup <bho|docobj> <full-path-to-dll>\n";
        return 2;
    }
    std::wstring cmd = argv[1]; std::wstring type = argv[2]; std::wstring dll = argv[3];
    bool bho = (type == L"bho");
    bool doc = (type == L"docobj");
    if (!bho && !doc) { std::wcerr << L"Unknown type\n"; return 2; }
    GUID clsid = bho ? CLSID_RebornBHO : CLSID_RebornDocObject;
    const wchar_t* name = bho ? L"IE Reborn BHO (Phase73 prototype)" : L"IE Reborn DocObject (Phase73 prototype)";
    auto plan = Planned(dll, clsid, name, bho);

    if (cmd == L"plan") { Print(plan); return 0; }
    if (cmd == L"cleanup") {
        std::wcout << L"Type YES to DELETE ONLY the listed HKCU keys: ";
        std::wstring confirm; std::getline(std::wcin, confirm);
        if (confirm != L"YES") { std::wcout << L"Cancelled.\n"; return 1; }
        HRESULT hr1 = reborn::com::UnregisterComServerHKCU(clsid);
        HRESULT hr2 = bho ? reborn::com::UnregisterBHOUnderHKCU(clsid) : S_OK;
        std::wcout << L"UnregisterComServerHKCU hr=0x" << std::hex << (unsigned)hr1 << L" BHO hr=0x" << (unsigned)hr2 << L"\n";
        return (FAILED(hr1) || FAILED(hr2)) ? 3 : 0;
    }
    if (cmd == L"apply") {
        std::wcout << L"Planned HKCU entries:\n"; Print(plan);
        std::wcout << L"\nType YES to write ONLY these HKCU entries: ";
        std::wstring confirm; std::getline(std::wcin, confirm);
        if (confirm != L"YES") { std::wcout << L"Cancelled. No changes made.\n"; return 1; }
        reborn::com::SetModuleInstance(GetModuleHandleW(nullptr));
        // DllRegisterServer-style HKCU writes (explicit user-confirmed action)
        HRESULT hr = reborn::com::RegisterComServerHKCU(clsid, name, L"Apartment", dll.c_str());
        if (SUCCEEDED(hr) && bho) hr = reborn::com::RegisterBHOUnderHKCU(clsid, name);
        std::wcout << L"Result hr=0x" << std::hex << (unsigned)hr << L"\n";
        std::wofstream log(L"phase73c1-registration-log.txt", std::ios::app);
        log << (SUCCEEDED(hr) ? L"APPLIED" : L"FAILED") << L" " << type << L" " << dll << L" hr=0x" << std::hex << (unsigned)hr << L"\n";
        for (auto& x : plan) log << x.key << L" | " << x.name << L" = " << x.value << L"\n";
        return FAILED(hr) ? 3 : 0;
    }
    std::wcerr << L"Unknown command\n"; return 2;
}

