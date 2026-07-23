#include "BCryptAlgorithmHandle.h"

#include <stdexcept>

AlgorithmHandle::AlgorithmHandle(LPCWSTR algorithm_id) {
    const NTSTATUS status = BCryptOpenAlgorithmProvider(&handle_, algorithm_id, nullptr, 0);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("BCryptOpenAlgorithmProvider failed");
    }
}

AlgorithmHandle::~AlgorithmHandle() {
    BCryptCloseAlgorithmProvider(handle_, 0);
}
