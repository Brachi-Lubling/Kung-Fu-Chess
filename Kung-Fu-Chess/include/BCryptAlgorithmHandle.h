#pragma once

#include <windows.h>

#include <bcrypt.h>

// Owns a BCRYPT_ALG_HANDLE for the lifetime of the wrapper.
class AlgorithmHandle {
public:
    explicit AlgorithmHandle(LPCWSTR algorithm_id);
    ~AlgorithmHandle();

    AlgorithmHandle(const AlgorithmHandle&) = delete;
    AlgorithmHandle& operator=(const AlgorithmHandle&) = delete;

    BCRYPT_ALG_HANDLE get() const { return handle_; }

private:
    BCRYPT_ALG_HANDLE handle_ = nullptr;
};
