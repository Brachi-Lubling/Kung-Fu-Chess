#include "auth/PasswordHasher.h"

#include <stdexcept>
#include <vector>

#include "Constants.h"

#ifdef _WIN32

#include <windows.h>

#include <bcrypt.h>

#include "auth/BCryptAlgorithmHandle.h"
#include "auth/BCryptHashHandle.h"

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

}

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

#else

#include <openssl/evp.h>
#include <openssl/rand.h>

namespace {

std::string to_hex(const std::vector<unsigned char>& bytes) {
    static const char kHexDigits[] = "0123456789abcdef";

    std::string hex;
    hex.reserve(bytes.size() * 2);
    for (unsigned char byte : bytes) {
        hex += kHexDigits[byte >> 4];
        hex += kHexDigits[byte & 0x0F];
    }

    return hex;
}

}

std::string PasswordHasher::generate_salt() {
    std::vector<unsigned char> salt_bytes(constants::kPasswordSaltBytes);

    if (RAND_bytes(salt_bytes.data(), static_cast<int>(salt_bytes.size())) != 1) {
        throw std::runtime_error("RAND_bytes failed");
    }

    return to_hex(salt_bytes);
}

std::string PasswordHasher::hash(const std::string& password, const std::string& salt) {
    const std::string salted = salt + password;

    std::vector<unsigned char> digest(EVP_MAX_MD_SIZE);
    unsigned int digest_length = 0;

    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (ctx == nullptr) {
        throw std::runtime_error("EVP_MD_CTX_new failed");
    }
    const bool ok = EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr) == 1 &&
                     EVP_DigestUpdate(ctx, salted.data(), salted.size()) == 1 &&
                     EVP_DigestFinal_ex(ctx, digest.data(), &digest_length) == 1;
    EVP_MD_CTX_free(ctx);
    if (!ok) {
        throw std::runtime_error("EVP SHA-256 digest failed");
    }

    digest.resize(digest_length);
    return to_hex(digest);
}

#endif

bool PasswordHasher::verify(const std::string& password, const std::string& salt, const std::string& expected_hash) {
    return hash(password, salt) == expected_hash;
}
