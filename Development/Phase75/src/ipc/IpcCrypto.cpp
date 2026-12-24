#include "ipc/IpcCrypto.h"
#include <windows.h>
#include <bcrypt.h>
#include <dpapi.h>
#include <algorithm>
#include <cstring>

namespace phase75::ipc {
namespace {

void AppendU32(std::string* out, uint32_t v) {
  for (int i = 0; i < 4; ++i) out->push_back(static_cast<char>((v >> (8 * i)) & 0xff));
}
void AppendU64(std::string* out, uint64_t v) {
  for (int i = 0; i < 8; ++i) out->push_back(static_cast<char>((v >> (8 * i)) & 0xff));
}

} // namespace

bool GenerateRandomBytes(void* out, size_t len) {
  if (!out || len == 0 || len > 0xffffffffULL) return false;
  return SUCCEEDED(BCryptGenRandom(nullptr, static_cast<PUCHAR>(out), static_cast<ULONG>(len),
                                   BCRYPT_USE_SYSTEM_PREFERRED_RNG));
}

std::string GenerateRandomString(size_t len) {
  std::string s(len, '\0');
  if (!s.empty() && !GenerateRandomBytes(s.data(), s.size())) {
    SecureClear(&s);
    s.clear();
  }
  return s;
}

bool HmacSha256(const std::string& key, const std::string& message, std::string* out) {
  if (!out || key.empty()) return false;
  out->clear();
  BCRYPT_ALG_HANDLE alg = nullptr;
  BCRYPT_HASH_HANDLE hash = nullptr;
  bool ok = false;
  do {
    if (FAILED(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr,
                                           BCRYPT_ALG_HANDLE_HMAC_FLAG))) break;
    DWORD cb_hash = 0, cb_ret = 0;
    if (FAILED(BCryptGetProperty(alg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&cb_hash),
                                 sizeof(cb_hash), &cb_ret, 0))) break;
    if (FAILED(BCryptCreateHash(alg, &hash, nullptr, 0,
                                reinterpret_cast<PUCHAR>(const_cast<char*>(key.data())),
                                static_cast<ULONG>(key.size()), 0))) break;
    if (!message.empty() &&
        FAILED(BCryptHashData(hash, reinterpret_cast<PUCHAR>(const_cast<char*>(message.data())),
                              static_cast<ULONG>(message.size()), 0))) break;
    out->resize(cb_hash);
    if (FAILED(BCryptFinishHash(hash, reinterpret_cast<PUCHAR>(out->data()), cb_hash, 0))) {
      SecureClear(out);
      break;
    }
    ok = true;
  } while (false);
  if (hash) BCryptDestroyHash(hash);
  if (alg) BCryptCloseAlgorithmProvider(alg, 0);
  if (!ok) out->clear();
  return ok;
}

bool ConstantTimeEqual(const std::string& a, const std::string& b) {
  volatile unsigned char diff = 0;
  const size_t n = std::max(a.size(), b.size());
  for (size_t i = 0; i < n; ++i) {
    const unsigned char ca = i < a.size() ? static_cast<unsigned char>(a[i]) : 0;
    const unsigned char cb = i < b.size() ? static_cast<unsigned char>(b[i]) : 0;
    diff |= static_cast<unsigned char>(ca ^ cb);
  }
  if (a.size() != b.size()) diff |= 1;
  return diff == 0;
}

void SecureClear(std::string* s) {
  if (s && !s->empty()) {
    SecureClear(s->data(), s->size());
    s->clear();
  }
}

void SecureClear(void* data, size_t len) {
  if (data && len) SecureZeroMemory(data, len);
}

bool ProtectUserBlob(const std::string& plaintext, std::string* blob) {
  if (!blob || plaintext.empty() || plaintext.size() > 0xffffffffULL) return false;
  blob->clear();
  DATA_BLOB in{static_cast<DWORD>(plaintext.size()),
               reinterpret_cast<BYTE*>(const_cast<char*>(plaintext.data()))};
  DATA_BLOB out{0, nullptr};
  if (!CryptProtectData(&in, L"IE-Reborn-Phase75-IPC", nullptr, nullptr, nullptr,
                        CRYPTPROTECT_UI_FORBIDDEN, &out)) {
    return false;
  }
  blob->assign(reinterpret_cast<const char*>(out.pbData), out.cbData);
  SecureClear(out.pbData, out.cbData);
  LocalFree(out.pbData);
  return true;
}

bool UnprotectUserBlob(const std::string& blob, std::string* plaintext) {
  if (!plaintext || blob.empty() || blob.size() > 0xffffffffULL) return false;
  plaintext->clear();
  DATA_BLOB in{static_cast<DWORD>(blob.size()),
               reinterpret_cast<BYTE*>(const_cast<char*>(blob.data()))};
  DATA_BLOB out{0, nullptr};
  if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &out)) {
    return false;
  }
  plaintext->assign(reinterpret_cast<const char*>(out.pbData), out.cbData);
  SecureClear(out.pbData, out.cbData);
  LocalFree(out.pbData);
  return true;
}

std::string BuildAuthTranscript(const std::string& server_nonce,
                                const std::string& client_nonce,
                                uint64_t session_id,
                                uint32_t client_pid,
                                uint32_t client_session_id,
                                const std::string& client_sid,
                                const std::string& pipe_name) {
  std::string t;
  t.reserve(64 + server_nonce.size() + client_nonce.size() + client_sid.size() + pipe_name.size());
  t.append("IE-REBORN-P75-AUTH-v1", 21);
  t.push_back('\0');
  t.append(server_nonce);
  t.append(client_nonce);
  AppendU64(&t, session_id);
  AppendU32(&t, client_pid);
  AppendU32(&t, client_session_id);
  t.append(client_sid);
  t.push_back('\0');
  t.append(pipe_name);
  t.push_back('\0');
  return t;
}

} // namespace phase75::ipc
