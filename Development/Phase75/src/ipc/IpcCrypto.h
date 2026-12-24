#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace phase75::ipc {

// Windows CNG / DPAPI wrappers. No custom cryptography and no embedded secrets.
bool GenerateRandomBytes(void* out, size_t len);
std::string GenerateRandomString(size_t len);
bool HmacSha256(const std::string& key, const std::string& message, std::string* out);
bool ConstantTimeEqual(const std::string& a, const std::string& b);
void SecureClear(std::string* s);
void SecureClear(void* data, size_t len);

// User-scoped DPAPI (CRYPTPROTECT_UI_FORBIDDEN). Unprotect succeeds only under the
// same Windows user profile that protected the blob.
bool ProtectUserBlob(const std::string& plaintext, std::string* blob);
bool UnprotectUserBlob(const std::string& blob, std::string* plaintext);

// Canonical OS-bound authentication transcript shared by client and server.
// Server substitutes OS-derived client identity; client uses its own OS identity.
std::string BuildAuthTranscript(const std::string& server_nonce,
                                const std::string& client_nonce,
                                uint64_t session_id,
                                uint32_t client_pid,
                                uint32_t client_session_id,
                                const std::string& client_sid,
                                const std::string& pipe_name);

} // namespace phase75::ipc
