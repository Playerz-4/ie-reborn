#include <windows.h>
#include <objbase.h>
#include <ocidl.h>
#include <stdio.h>
#include <string>

static void PrintHr(const char* label, HRESULT hr) {
  printf("%s=0x%08lX\n", label, static_cast<unsigned long>(hr));
}

int wmain(int argc, wchar_t** argv) {
  if (argc < 2) {
    printf("usage: Phase75AtlClassFactoryDiag.exe <dll-path> [clsid-guid-string]\n");
    return 2;
  }
  const wchar_t* dllPath = argv[1];
  const wchar_t* clsidStr = (argc >= 3) ? argv[2] : L"{D7A4B8C1-6D31-4F2A-9E55-100000000001}";

  printf("DLL_PATH=%ls\n", dllPath);
  printf("CLSID=%ls\n", clsidStr);

  HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  PrintHr("CoInitializeEx", hrCo);

  HMODULE mod = LoadLibraryW(dllPath);
  if (!mod) {
    printf("LOAD_LIBRARY_FAILED=%lu\n", GetLastError());
    if (SUCCEEDED(hrCo)) CoUninitialize();
    return 3;
  }
  printf("LOAD_LIBRARY=OK\n");

  auto fn = reinterpret_cast<HRESULT (STDAPICALLTYPE*)(REFCLSID, REFIID, LPVOID*)>(GetProcAddress(mod, "DllGetClassObject"));
  if (!fn) {
    printf("GETPROC_DllGetClassObject_FAILED=%lu\n", GetLastError());
    FreeLibrary(mod);
    if (SUCCEEDED(hrCo)) CoUninitialize();
    return 4;
  }
  printf("GETPROC_DllGetClassObject=OK\n");

  CLSID clsid{};
  HRESULT hrParse = CLSIDFromString(const_cast<wchar_t*>(clsidStr), &clsid);
  PrintHr("CLSIDFromString", hrParse);
  if (FAILED(hrParse)) { FreeLibrary(mod); if (SUCCEEDED(hrCo)) CoUninitialize(); return 5; }

  // Negative check: intentionally unknown CLSID must be rejected.
  CLSID unknown = {0x11111111,0x2222,0x3333,{0x44,0x55,0x66,0x77,0x88,0x99,0xAA,0xBB}};
  IClassFactory* unkFactory = nullptr;
  HRESULT hrUnknown = fn(unknown, IID_IClassFactory, reinterpret_cast<void**>(&unkFactory));
  PrintHr("DllGetClassObject_UNKNOWN_CLSID", hrUnknown);
  if (unkFactory) { unkFactory->Release(); unkFactory = nullptr; }

  IClassFactory* factory = nullptr;
  HRESULT hrFactory = fn(clsid, IID_IClassFactory, reinterpret_cast<void**>(&factory));
  PrintHr("DllGetClassObject_REQUESTED_CLSID", hrFactory);
  if (FAILED(hrFactory) || !factory) {
    printf("FACTORY=UNAVAILABLE\n");
    FreeLibrary(mod);
    if (SUCCEEDED(hrCo)) CoUninitialize();
    return 10;
  }
  printf("FACTORY=OK\n");

  IUnknown* obj = nullptr;
  HRESULT hrCreate = factory->CreateInstance(nullptr, IID_IUnknown, reinterpret_cast<void**>(&obj));
  PrintHr("CreateInstance_IUnknown", hrCreate);

  if (SUCCEEDED(hrCreate) && obj) {
    IObjectWithSite* site = nullptr;
    HRESULT hrSite = obj->QueryInterface(IID_IObjectWithSite, reinterpret_cast<void**>(&site));
    PrintHr("QI_IObjectWithSite", hrSite);
    if (site) site->Release();
  } else {
    printf("QI_IObjectWithSite=SKIPPED\n");
  }

  if (obj) obj->Release();
  factory->Release();
  FreeLibrary(mod);
  printf("CLEANUP=OK\n");
  if (SUCCEEDED(hrCo)) CoUninitialize();
  return (SUCCEEDED(hrFactory) && SUCCEEDED(hrCreate)) ? 0 : 11;
}
