#include "auth/BCryptAlgorithmHandle.h"

#include <stdexcept>

BCryptAlgorithmHandle::BCryptAlgorithmHandle(LPCWSTR algorithm_id) {
    const NTSTATUS status = BCryptOpenAlgorithmProvider(&handle_, algorithm_id, nullptr, 0);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("BCryptOpenAlgorithmProvider failed");
    }
}

BCryptAlgorithmHandle::~BCryptAlgorithmHandle() {
    BCryptCloseAlgorithmProvider(handle_, 0);
}
