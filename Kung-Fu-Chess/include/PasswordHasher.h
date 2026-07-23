#pragma once

#include <string>

// Stateless password-hashing utility built on Windows CNG (bcrypt.h): SHA-256 of
// (salt + password), with a caller-supplied per-account salt. Deliberately not a slow
// KDF (no iteration count, unlike PBKDF2/Argon2/bcrypt-the-algorithm) -- salting only,
// a known, accepted tradeoff for now.
class PasswordHasher {
public:
    // 16 cryptographically random bytes, hex-encoded (32 hex chars).
    static std::string generate_salt();

    // Deterministic given the same password+salt: SHA-256(salt + password), hex-encoded.
    static std::string hash(const std::string& password, const std::string& salt);

    // True iff hash(password, salt) == expected_hash.
    static bool verify(const std::string& password, const std::string& salt, const std::string& expected_hash);
};
