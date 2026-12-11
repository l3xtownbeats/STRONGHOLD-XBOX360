#include "gamepad_config_store.h"

#include <stdlib.h>

#include "platform_file.h"

enum {
    GENERIC_WRITE_ACCESS = 0x40000000u,
    FILE_SHARE_READ_ONLY = 0x00000001u,
    CREATE_ALWAYS_DISPOSITION = 2u,
    FILE_ATTRIBUTE_NORMAL_VALUE = 0x00000080u
};

bool stronghold_gamepad_config_load_profile(StrongholdGamepadConfig *config)
{
    if (config == NULL)
        return false;

    size_t bytes_read = 0u;
    uint8_t *const blob = stronghold_platform_read_file(
        STRONGHOLD_GAMEPAD_CONFIG_PATH,
        STRONGHOLD_GAMEPAD_CONFIG_BLOB_BYTES,
        &bytes_read);
    if (blob == NULL)
        return false;

    StrongholdGamepadConfig decoded;
    const bool valid = stronghold_gamepad_config_decode(
        blob, bytes_read, &decoded);
    free(blob);
    if (!valid)
        return false;

    *config = decoded;
    return true;
}

bool stronghold_gamepad_config_save_profile(
    const StrongholdGamepadConfig *config)
{
    uint8_t blob[STRONGHOLD_GAMEPAD_CONFIG_BLOB_BYTES];
    if (!stronghold_gamepad_config_encode(config, blob))
        return false;

    const char *const directory = "game:/GameData/config";
    if (!stronghold_platform_path_exists(directory, true)) {
        uint32_t directory_error = 0u;
        if (!stronghold_platform_create_directory(
                NULL, directory, &directory_error) &&
            !stronghold_platform_path_exists(directory, true))
            return false;
    }

    uint32_t handle = 0u;
    uint64_t existing_size = 0u;
    uint32_t last_error = 0u;
    if (!stronghold_platform_win32_file_open(
            NULL, STRONGHOLD_GAMEPAD_CONFIG_PATH,
            GENERIC_WRITE_ACCESS, FILE_SHARE_READ_ONLY,
            CREATE_ALWAYS_DISPOSITION, FILE_ATTRIBUTE_NORMAL_VALUE,
            &handle, &existing_size, &last_error))
        return false;

    size_t bytes_written = 0u;
    const bool wrote = stronghold_platform_win32_file_write(
        NULL, handle, 0u, blob, sizeof(blob), &bytes_written, &last_error);
    const bool flushed = wrote && bytes_written == sizeof(blob) &&
        stronghold_platform_win32_file_flush(NULL, handle, &last_error);
    const bool closed = stronghold_platform_win32_file_close(
        NULL, handle, &last_error);
    return flushed && closed;
}
