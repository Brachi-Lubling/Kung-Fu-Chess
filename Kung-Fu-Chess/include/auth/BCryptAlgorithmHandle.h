#pragma once

#include <windows.h>

#include <bcrypt.h>

class BCryptAlgorithmHandle {
public:
    explicit BCryptAlgorithmHandle(LPCWSTR algorithm_id);
    ~BCryptAlgorithmHandle();

    BCryptAlgorithmHandle(const BCryptAlgorithmHandle&) = delete;
    BCryptAlgorithmHandle& operator=(const BCryptAlgorithmHandle&) = delete;

    BCRYPT_ALG_HANDLE get() const { return handle_; }

private:
    BCRYPT_ALG_HANDLE handle_ = nullptr;
};
