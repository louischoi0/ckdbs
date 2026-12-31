#include "kds/storage/keystone.hpp"

#include <string>

namespace kds {

StatusOr<std::uint64_t> Keystone::Encode(std::uint64_t id, std::uint8_t flags,
                                          std::uint8_t reserved) {
    if (id > kMaxKeystoneId) {
        return Status::InvalidArgument("Keystone id " + std::to_string(id) +
                                       " exceeds the id space (max " +
                                       std::to_string(kMaxKeystoneId) + ")");
    }

    if ((reserved >> kKeystoneReservedBits) != 0) {
        return Status::InvalidArgument("Keystone reserved field " + std::to_string(reserved) +
                                       " does not fit its " +
                                       std::to_string(kKeystoneReservedBits) + " bits");
    }

    std::uint64_t word = id;
    word |= static_cast<std::uint64_t>(flags) << kKeystoneIdBits;
    word |= static_cast<std::uint64_t>(reserved) << (kKeystoneIdBits + kKeystoneFlagsBits);
    return word;
}

StatusOr<std::uint64_t> KeystoneIdOfPayload(std::span<const std::byte> payload) {
    if (const auto id = TryKeystoneIdOfPayload(payload); id.has_value()) return *id;
    return Status::Corruption("tuple payload is shorter than its Keystone word");
}

Status RequirePayloadCarries(std::span<const std::byte> payload, std::uint64_t id) {
    auto encoded_id = KeystoneIdOfPayload(payload);
    if (!encoded_id.ok()) return encoded_id.status();
    if (encoded_id.value() != id) {
        return Status::Corruption("tuple's Keystone id " + std::to_string(encoded_id.value()) +
                                  " does not match the id being inserted (" + std::to_string(id) +
                                  ")");
    }
    return Status::OK();
}

}  // namespace kds
