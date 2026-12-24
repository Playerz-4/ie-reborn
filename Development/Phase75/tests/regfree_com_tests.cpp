#include <windows.h>
#include <objbase.h>
#include <iostream>
#include <string>
#include <filesystem>
#include <fstream>

#include "bho/RebornBHO.h"
#include "bho/BhoCom.h"

static int g_fail = 0;
#define CHECK(name, cond) do { \
  if (cond) { std::cout << "PASS: " << name << "\n"; } \
  else { std::cout << "FAIL: " << name << "\n"; ++g_fail; } \
} while(0)

static std::wstring ExeDir() {
  wchar_t buf[MAX_PATH];
  DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
  std::wstring p(buf, n);
  auto pos = p.find_last_of(L"\\/");
  return pos == std::wstring::npos ? L"." : p.substr(0, pos);
}

static bool FileExists(const std::wstring& p) {
  return std::filesystem::exists(std::filesystem::path(p));
}

static bool RegKeyExistsForClsid() {
  HKEY h = nullptr;
  // Read-only check. Never create/write.
  LONG r = RegOpenKeyExW(HKEY_CLASSES_ROOT,
                         L"CLSID\\{D7A4B8C1-6D31-4F2A-9E55-100000000001}", 0, KEY_READ, &h);
  if (h) RegCloseKey(h);
  return r == ERROR_SUCCESS;
}

static std::string Arch() {
#if defined(_M_X64)
  return "amd64";
#elif defined(_M_IX86)
  return "x86";
#else
  return "*";
#endif
}

static std::wstring WriteManifest(const std::wstring& dir) {
  std::wstring manifest = dir + L"\\Phase75BhoSkeleton.regfree.manifest";
  std::ofstream out(std::filesystem::path(manifest), std::ios::binary);
  std::string arch = Arch();
  std::string xml =
    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
    "<assembly xmlns=\"urn:schemas-microsoft-com:asm.v1\" manifestVersion=\"1.0\">\n"
    "  <assemblyIdentity type=\"win32\" name=\"Phase75BhoSkeleton.RegFree\" version=\"1.0.0.0\" processorArchitecture=\"" + arch + "\"/>\n"
    "  <file name=\"Phase75BhoSkeleton.dll\">\n"
    "    <comClass clsid=\"{D7A4B8C1-6D31-4F2A-9E55-100000000001}\" threadingModel=\"Apartment\" progid=\"IEReborn.Phase75BHO\"/>\n"
    "  </file>\n"
    "</assembly>\n";
  out.write(xml.data(), (std::streamsize)xml.size());
  out.close();
  return manifest;
}

int main() {
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  const std::wstring dir = ExeDir();
  const std::wstring dll = dir + L"\\Phase75BhoSkeleton.dll";
  CHECK("Phase75BhoSkeleton.dll exists next to test", FileExists(dll));

  const bool regBefore = RegKeyExistsForClsid();
  CHECK("CLSID not registered in HKCR before test (read-only check)", !regBefore);
  if (regBefore) {
    std::cout << "NOTE: CLSID already registered; reg-free activation test would be ambiguous. No writes performed.\n";
    CoUninitialize();
    return 2;
  }

  const std::wstring manifest = WriteManifest(dir);
  CHECK("manifest written (temp test artifact)", FileExists(manifest));

  ACTCTXW actctx{};
  actctx.cbSize = sizeof(actctx);
  actctx.lpSource = manifest.c_str();
  actctx.lpAssemblyDirectory = dir.c_str();
  actctx.dwFlags = ACTCTX_FLAG_ASSEMBLY_DIRECTORY_VALID;

  ULONG_PTR cookie = 0;
  HANDLE ctx = CreateActCtxW(&actctx);
  CHECK("CreateActCtxW succeeded", ctx != INVALID_HANDLE_VALUE);
  if (ctx == INVALID_HANDLE_VALUE) {
    std::cout << "CreateActCtxW error=" << GetLastError() << "\n";
    CoUninitialize();
    return 1;
  }

  BOOL activated = ActivateActCtx(ctx, &cookie);
  CHECK("ActivateActCtx succeeded", activated == TRUE);
  if (!activated) {
    std::cout << "ActivateActCtx error=" << GetLastError() << "\n";
    ReleaseActCtx(ctx);
    CoUninitialize();
    return 1;
  }

  IUnknown* unk = nullptr;
  HRESULT hr = CoCreateInstance(phase75::CLSID_RebornBHO, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IUnknown, reinterpret_cast<void**>(&unk));
  std::cout << "CoCreateInstance HRESULT=0x" << std::hex << (unsigned)hr << std::dec << "\n";
  CHECK("CoCreateInstance via reg-free activation context succeeded", SUCCEEDED(hr) && unk != nullptr);

  if (unk) {
    IObjectWithSite* site = nullptr;
    HRESULT hrSite = unk->QueryInterface(IID_IObjectWithSite, reinterpret_cast<void**>(&site));
    CHECK("QI IObjectWithSite succeeded", SUCCEEDED(hrSite) && site != nullptr);
    if (site) site->Release();

    IOleCommandTarget* cmd = nullptr;
    HRESULT hrCmd = unk->QueryInterface(IID_IOleCommandTarget, reinterpret_cast<void**>(&cmd));
    CHECK("QI IOleCommandTarget succeeded", SUCCEEDED(hrCmd) && cmd != nullptr);
    if (cmd) cmd->Release();

    unk->Release();
  }

  DeactivateActCtx(0, cookie);
  ReleaseActCtx(ctx);

  const bool regAfter = RegKeyExistsForClsid();
  CHECK("CLSID still not registered after test (no registry writes)", !regAfter);

  // Confirm CoCreateInstance fails without activation context (proves test is meaningful).
  IUnknown* unk2 = nullptr;
  HRESULT hr2 = CoCreateInstance(phase75::CLSID_RebornBHO, nullptr, CLSCTX_INPROC_SERVER,
                                 IID_IUnknown, reinterpret_cast<void**>(&unk2));
  std::cout << "CoCreateInstance without context HRESULT=0x" << std::hex << (unsigned)hr2 << std::dec << "\n";
  CHECK("CoCreateInstance WITHOUT activation context fails (expected)", FAILED(hr2));
  if (unk2) unk2->Release();

  CoUninitialize();

  if (g_fail == 0) {
    std::cout << "ALL PASS\n";
    return 0;
  }
  std::cout << "FAILURES=" << g_fail << "\n";
  return 1;
}

