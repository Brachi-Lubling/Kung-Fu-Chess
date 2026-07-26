#include "lobby/RoomCodeGenerator.h"

#include <array>
#include <stdexcept>

#include <windows.h>

#include <bcrypt.h>

#include "Constants.h"

namespace {

constexpr char kAlphabet[] = "23456789ABCDEFGHJKMNPQRSTUVWXYZ";
constexpr std::size_t kAlphabetSize = sizeof(kAlphabet) - 1;

}

std::string RoomCodeGenerator::generate() {
    std::array<UCHAR, constants::kRoomCodeLength> random_bytes{};

    const NTSTATUS status = BCryptGenRandom(nullptr, random_bytes.data(), static_cast<ULONG>(random_bytes.size()),
                                              BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("BCryptGenRandom failed");
    }

    std::string code;
    code.reserve(constants::kRoomCodeLength);
    for (const UCHAR byte : random_bytes) {
        code += kAlphabet[byte % kAlphabetSize];
    }

    return code;
}
