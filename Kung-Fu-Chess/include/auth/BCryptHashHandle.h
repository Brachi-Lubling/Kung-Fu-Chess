#pragma once

#include <vector>

#include <windows.h>

#include <bcrypt.h>

// Owns a BCRYPT_HASH_HANDLE for the lifetime of the wrapper. hash_object must outlive
// this handle -- CNG uses it as the hash's working memory rather than owning a copy.
class BCryptHashHandle {
public:
    BCryptHashHandle(BCRYPT_ALG_HANDLE algorithm, std::vector<UCHAR>& hash_object);
    ~BCryptHashHandle();

    BCryptHashHandle(const BCryptHashHandle&) = delete;
    BCryptHashHandle& operator=(const BCryptHashHandle&) = delete;

    BCRYPT_HASH_HANDLE get() const { return handle_; }

private:
    BCRYPT_HASH_HANDLE handle_ = nullptr;
};
