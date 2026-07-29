#include "lobby/RoomCodeGenerator.h"

#include <array>
#include <stdexcept>

#include "Constants.h"

#ifdef _WIN32

#include <windows.h>

#include <bcrypt.h>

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

#else

#include <openssl/rand.h>

namespace {

constexpr char kAlphabet[] = "23456789ABCDEFGHJKMNPQRSTUVWXYZ";
constexpr std::size_t kAlphabetSize = sizeof(kAlphabet) - 1;

}

std::string RoomCodeGenerator::generate() {
    std::array<unsigned char, constants::kRoomCodeLength> random_bytes{};

    if (RAND_bytes(random_bytes.data(), static_cast<int>(random_bytes.size())) != 1) {
        throw std::runtime_error("RAND_bytes failed");
    }

    std::string code;
    code.reserve(constants::kRoomCodeLength);
    for (const unsigned char byte : random_bytes) {
        code += kAlphabet[byte % kAlphabetSize];
    }

    return code;
}

#endif
