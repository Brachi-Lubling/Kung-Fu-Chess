#include "auth/PasswordHasher.h"

#include <stdexcept>
#include <vector>

#include <windows.h>

#include <bcrypt.h>

#include "auth/BCryptAlgorithmHandle.h"
#include "auth/BCryptHashHandle.h"
#include "Constants.h"

namespace {

std::string to_hex(const std::vector<UCHAR>& bytes) {
    static const char kHexDigits[] = "0123456789abcdef";

    std::string hex;
    hex.reserve(bytes.size() * 2);
    for (UCHAR byte : bytes) {
        hex += kHexDigits[byte >> 4];
        hex += kHexDigits[byte & 0x0F];
    }

    return hex;
}

DWORD get_dword_property(BCRYPT_ALG_HANDLE algorithm, LPCWSTR property) {
    DWORD value = 0;
    DWORD bytes_copied = 0;
    const NTSTATUS status = BCryptGetProperty(algorithm, property, reinterpret_cast<PUCHAR>(&value), sizeof(value),
                                                &bytes_copied, 0);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("BCryptGetProperty failed");
    }

    return value;
}

} // namespace

std::string PasswordHasher::generate_salt() {
    std::vector<UCHAR> salt_bytes(constants::kPasswordSaltBytes);

    const NTSTATUS status = BCryptGenRandom(nullptr, salt_bytes.data(), static_cast<ULONG>(salt_bytes.size()),
                                              BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("BCryptGenRandom failed");
    }

    return to_hex(salt_bytes);
}

std::string PasswordHasher::hash(const std::string& password, const std::string& salt) {
    BCryptAlgorithmHandle algorithm(BCRYPT_SHA256_ALGORITHM);

    const DWORD object_length = get_dword_property(algorithm.get(), BCRYPT_OBJECT_LENGTH);
    const DWORD hash_length = get_dword_property(algorithm.get(), BCRYPT_HASH_LENGTH);

    std::vector<UCHAR> hash_object(object_length);
    BCryptHashHandle hash_handle(algorithm.get(), hash_object);

    const std::string salted = salt + password;
    NTSTATUS status = BCryptHashData(hash_handle.get(), reinterpret_cast<PUCHAR>(const_cast<char*>(salted.data())),
                                       static_cast<ULONG>(salted.size()), 0);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("BCryptHashData failed");
    }

    std::vector<UCHAR> digest(hash_length);
    status = BCryptFinishHash(hash_handle.get(), digest.data(), static_cast<ULONG>(digest.size()), 0);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("BCryptFinishHash failed");
    }

    return to_hex(digest);
}

bool PasswordHasher::verify(const std::string& password, const std::string& salt, const std::string& expected_hash) {
    return hash(password, salt) == expected_hash;
}
