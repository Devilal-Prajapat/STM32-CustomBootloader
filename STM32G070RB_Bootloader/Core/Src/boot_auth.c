#include "boot_auth.h"
#include "boot_log.h"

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
#include "../Crypto/uECC.h"

static const uint8_t BOOT_AUTH_PUBLIC_KEY_ID[4] = {
    0x8B, 0x94, 0x2A, 0xD6
};

static const uint8_t BOOT_AUTH_PUBLIC_KEY[64] = {
    0x2C,0xC5,0x74,0x50,0xFF,0x78,0x48,0x87,
    0xA8,0x34,0xC9,0x53,0x29,0x6A,0x60,0x10,
    0x76,0xF0,0x4B,0x22,0x40,0xFA,0x68,0x17,
    0xFC,0xD2,0x38,0xFE,0x82,0xFC,0x4F,0xE6,
    0x66,0x3C,0x01,0xAB,0xB9,0x71,0xFE,0x08,
    0xFC,0xB5,0x5A,0x8B,0x5A,0xD8,0x08,0x64,
    0x63,0x1E,0xBA,0x48,0xA1,0x6B,0xCC,0x29,
    0x9C,0x77,0x19,0x62,0x90,0x8F,0x88,0x34
};

static void write_u32_le(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8U);
    bytes[2] = (uint8_t)(value >> 16U);
    bytes[3] = (uint8_t)(value >> 24U);
}

boot_auth_status_t boot_auth_verify(const boot_package_identity_t *identity)
{
    uint8_t signed_message[56];
    uint8_t signed_message_hash[32];

    if (identity == NULL) {
        return BOOT_AUTH_ERR_SIGNATURE;
    }

    if (memcmp(identity->public_key_id,
               BOOT_AUTH_PUBLIC_KEY_ID,
               sizeof(BOOT_AUTH_PUBLIC_KEY_ID)) != 0) {
        boot_log_write(BOOT_LOG_ERROR, "P-256 key ID mismatch");
        return BOOT_AUTH_ERR_KEY_ID;
    }

    memcpy(signed_message, "FWMGP256", 8U);
    write_u32_le(signed_message + 8U, identity->firmware_version);
    write_u32_le(signed_message + 12U, identity->application_size);
    write_u32_le(signed_message + 16U, identity->security_counter);
    write_u32_le(signed_message + 20U,
                 (uint32_t)BOOT_AUTH_PUBLIC_KEY_ID[0] |
                 ((uint32_t)BOOT_AUTH_PUBLIC_KEY_ID[1] << 8U) |
                 ((uint32_t)BOOT_AUTH_PUBLIC_KEY_ID[2] << 16U) |
                 ((uint32_t)BOOT_AUTH_PUBLIC_KEY_ID[3] << 24U));
    memcpy(signed_message + 24U,
           identity->payload_sha256,
           sizeof(identity->payload_sha256));

    boot_sha256(signed_message, sizeof(signed_message), signed_message_hash);

    if (uECC_verify(BOOT_AUTH_PUBLIC_KEY,
                    signed_message_hash,
                    sizeof(signed_message_hash),
                    identity->signature,
                    uECC_secp256r1()) != 1) {
        boot_log_write(BOOT_LOG_ERROR, "P-256 signature verification failed");
        return BOOT_AUTH_ERR_SIGNATURE;
    }

    boot_log_write(BOOT_LOG_INFO, "P-256 signature verification passed");
    return BOOT_AUTH_OK;
}
