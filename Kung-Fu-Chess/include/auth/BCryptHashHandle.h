#pragma once

#include <vector>

#include <windows.h>

#include <bcrypt.h>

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
