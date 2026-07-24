#include "auth/BCryptHashHandle.h"

#include <stdexcept>

BCryptHashHandle::BCryptHashHandle(BCRYPT_ALG_HANDLE algorithm, std::vector<UCHAR>& hash_object) {
    const NTSTATUS status = BCryptCreateHash(algorithm, &handle_, hash_object.data(),
                                             static_cast<ULONG>(hash_object.size()), nullptr, 0, 0);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("BCryptCreateHash failed");
    }
}

BCryptHashHandle::~BCryptHashHandle() {
    BCryptDestroyHash(handle_);
}
