#include "boot_auth.h"

#include <string.h>

#include "boot_sha256.h"

#define uECC_SUPPORTS_secp160r1 0
#define uECC_SUPPORTS_secp192r1 0
#define uECC_SUPPORTS_secp224r1 0
#define uECC_SUPPORTS_secp256r1 1
#define uECC_SUPPORTS_secp256k1 0
#define uECC_SUPPORTS_secp384r1 0
#define uECC_SUPPORTS_brainpoolP256r1 0
#define uECC_SUPPORTS_brainpoolP384r1 0
#define uECC_SUPPORTS_x25519 0
#define uECC_SUPPORTS_ed25519 0
#define uECC_SUPPORT_RECOVER_PUBKEY 0
#define uECC_SUPPORTS_SHA256 0
#define uECC_SUPPORTS_SHA512 0
#define uECC_SUPPORTS_ECDSA 1
#define uECC_OPTIMIZATION_LEVEL 1
#include "uECC.h"

static void write_u32_le(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8U);
    bytes[2] = (uint8_t)(value >> 16U);
    bytes[3] = (uint8_t)(value >> 24U);
}

boot_common_auth_status_t boot_common_auth_verify(const boot_package_identity_t *identity,
                                                 const boot_auth_config_t *config)
{
    uint8_t signed_message[56];
    uint8_t signed_message_hash[32];

    if ((identity == NULL) || (config == NULL) ||
        (config->public_key == NULL) ||
        (config->public_key_length != 64U) ||
        (config->public_key_id == NULL) ||
        (config->public_key_id_length != 4U)) {
        return BOOT_COMMON_AUTH_ERR_SIGNATURE;
    }

    if (memcmp(identity->public_key_id,
               config->public_key_id,
               config->public_key_id_length) != 0) {
        return BOOT_COMMON_AUTH_ERR_KEY_ID;
    }

    memcpy(signed_message, "FWMGP256", 8U);
    write_u32_le(signed_message + 8U, identity->firmware_version);
    write_u32_le(signed_message + 12U, identity->application_size);
    write_u32_le(signed_message + 16U, identity->security_counter);
    write_u32_le(signed_message + 20U,
                 (uint32_t)config->public_key_id[0] |
                 ((uint32_t)config->public_key_id[1] << 8U) |
                 ((uint32_t)config->public_key_id[2] << 16U) |
                 ((uint32_t)config->public_key_id[3] << 24U));
    memcpy(signed_message + 24U,
           identity->payload_sha256,
           sizeof(identity->payload_sha256));

    boot_sha256(signed_message, sizeof(signed_message), signed_message_hash);

    if (uECC_verify(config->public_key,
                    signed_message_hash,
                    sizeof(signed_message_hash),
                    identity->signature,
                    uECC_secp256r1()) != 1) {
        return BOOT_COMMON_AUTH_ERR_SIGNATURE;
    }

    return BOOT_COMMON_AUTH_OK;
}
