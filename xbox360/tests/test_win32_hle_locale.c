#include "guest_memory.h"
#include "guest_heap.h"
#include "recomp_call.h"
#include "recomp_cpu.h"
#include "recomp_dispatch.h"
#include "win32_hle.h"
#include "win32_hle_registry.h"
#include "win32_imports.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    GUEST_BASE = 0x00400000u,
    GUEST_SIZE = 0x00008000u,
    STACK_VA = 0x00401000u,
    RETURN_VA = 0x00402000u,
    VERSION_INFO_VA = 0x00403000u,
    LOCALE_TEXT_VA = 0x00404000u,
    LOCALE_TYPE_VA = 0x00404200u,
    FILETIME_VA = 0x00404300u,
    CONSOLE_MODE_VA = 0x00404340u,
    FAT_DATE_VA = 0x00404320u,
    FAT_TIME_VA = 0x00404322u,
    LOCALE_HEAP_BASE = 0x00407000u,
    LOCALE_ENUM_CALLBACK_VA = 0x00406000u,
    ENV_NAME_VA = 0x00406100u,
    ENV_VALUE_VA = 0x00406140u,
    OSVERSIONINFOA_BYTES = 148u,
    OSVERSIONINFOEXA_BYTES = 156u
};

static void write32(StrongholdGuestMemory *memory,
                    uint32_t address, uint32_t value)
{
    assert(stronghold_guest_write32(memory, address, value));
}

static uint32_t read32(StrongholdGuestMemory *memory, uint32_t address)
{
    uint32_t value = 0u;
    assert(stronghold_guest_read32(memory, address, &value));
    return value;
}

static uint8_t read8(StrongholdGuestMemory *memory, uint32_t address)
{
    uint8_t value = 0xFFu;
    assert(stronghold_guest_read8(memory, address, &value));
    return value;
}

static uint32_t resolve_import(
    StrongholdWin32ImportTable *imports, const char *name)
{
    StrongholdPe32Import probe = {0};
    uint32_t address = 0u;
    (void)strcpy(probe.module, "KERNEL32.dll");
    (void)strcpy(probe.name, name);
    assert(stronghold_win32_import_resolve(imports, &probe, &address));
    return address;
}

static void invoke(
    StrongholdX86CpuState *cpu,
    StrongholdGuestMemory *memory,
    const StrongholdRecompDispatch *dispatch,
    uint32_t import_va,
    uint32_t argument_count,
    const uint32_t *arguments)
{
    cpu->gpr[STRONGHOLD_X86_ESP] = STACK_VA;
    cpu->exception_code = 0u;
    write32(memory, STACK_VA, RETURN_VA);
    for (uint32_t i = 0u; i < argument_count; ++i)
        write32(memory, STACK_VA + 4u + i * 4u, arguments[i]);
    cpu->eip = import_va;
    assert(stronghold_recomp_step(dispatch, cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu->exception_code == 0u);
    assert(cpu->eip == RETURN_VA);
    assert(cpu->gpr[STRONGHOLD_X86_ESP] ==
           STACK_VA + 4u + argument_count * 4u);
}

static uint32_t locale_enum_callback_calls;
static uint32_t locale_enum_callback_mask;
static uint32_t locale_enum_stop_after;

static bool environment_has_entry(
    StrongholdGuestMemory *memory, uint32_t guest_va,
    const char *expected)
{
    char block[2048];
    if (memory == NULL || guest_va == 0u || expected == NULL ||
        !stronghold_guest_read_bytes(memory, guest_va, block, sizeof(block)))
        return false;
    size_t offset = 0u;
    while (offset < sizeof(block) && block[offset] != '\\0') {
        size_t length = 0u;
        while (offset + length < sizeof(block) &&
               block[offset + length] != '\\0')
            ++length;
        if (offset + length >= sizeof(block))
            return false;
        if (strlen(expected) == length &&
            memcmp(block + offset, expected, length) == 0)
            return true;
        offset += length + 1u;
    }
    return false;
}

static void test_locale_enum_callback(StrongholdX86CpuState *cpu)
{
    uint32_t locale_name_va = 0u;
    uint8_t locale_name[9] = {0};
    assert(cpu != NULL && cpu->memory != NULL);
    assert(stronghold_guest_read32(
        cpu->memory, cpu->gpr[STRONGHOLD_X86_ESP] + 4u,
        &locale_name_va));
    assert(stronghold_guest_read_bytes(
        cpu->memory, locale_name_va, locale_name, sizeof(locale_name)));

    if (memcmp(locale_name, "00000419", sizeof(locale_name)) == 0) {
        locale_enum_callback_mask |= 1u;
    } else if (memcmp(
                   locale_name, "00000409", sizeof(locale_name)) == 0) {
        locale_enum_callback_mask |= 2u;
    } else {
        assert(false && "unexpected EnumSystemLocalesA LCID string");
    }

    ++locale_enum_callback_calls;
    cpu->gpr[STRONGHOLD_X86_EAX] =
        (locale_enum_stop_after != 0u &&
         locale_enum_callback_calls >= locale_enum_stop_after)
            ? 0u : 1u;
    assert(stronghold_x86_ret32(cpu, cpu->memory, 4u));
}

int main(void)
{
    uint8_t arena[GUEST_SIZE] = {0};
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdGuestHeap guest_heap;
    StrongholdGuestHeapBlock guest_heap_blocks[16];
    StrongholdWin32ImportBinding import_storage[
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS];
    StrongholdWin32ImportTable imports;
    StrongholdRecompEntry dispatch_storage[
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS + 1u];
    StrongholdRecompDispatch dispatch;
    StrongholdX86CpuState cpu;
    size_t registered = 0u;

    assert(stronghold_guest_memory_init(
        &memory, arena, GUEST_BASE, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    assert(stronghold_guest_heap_init(
        &guest_heap, &memory, LOCALE_HEAP_BASE, 0x1000u,
        guest_heap_blocks, 16u));
    context.process_heap = &guest_heap;
    stronghold_win32_hle_set_standard_handles(
        &context, 0x100u, 0x104u, 0x108u);
    assert(stronghold_win32_import_table_init(
        &imports, import_storage,
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS));
    assert(stronghold_recomp_dispatch_init(
        &dispatch, dispatch_storage,
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS + 1u));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));
    cpu.host_context = &context;
    cpu.thread_id = 1u;

    assert(stronghold_win32_hle_register_implemented(
        &imports, &dispatch,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE, &registered) ==
        STRONGHOLD_WIN32_HLE_REGISTRY_OK);
    assert(registered == STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS);
    assert(stronghold_recomp_bind(
        &dispatch, LOCALE_ENUM_CALLBACK_VA, test_locale_enum_callback) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);

    const uint32_t get_acp = resolve_import(&imports, "GetACP");
    const uint32_t get_oemcp = resolve_import(&imports, "GetOEMCP");
    const uint32_t user_lcid =
        resolve_import(&imports, "GetUserDefaultLCID");
    const uint32_t system_lcid =
        resolve_import(&imports, "GetSystemDefaultLCID");
    const uint32_t get_version = resolve_import(&imports, "GetVersionExA");
    const uint32_t is_debugger =
        resolve_import(&imports, "IsDebuggerPresent");
    const uint32_t file_time_to_dos =
        resolve_import(&imports, "FileTimeToDosDateTime");
    const uint32_t get_console_mode =
        resolve_import(&imports, "GetConsoleMode");
    const uint32_t get_locale_info =
        resolve_import(&imports, "GetLocaleInfoA");
    const uint32_t is_valid_locale =
        resolve_import(&imports, "IsValidLocale");
    const uint32_t compare_string =
        resolve_import(&imports, "CompareStringA");
    const uint32_t get_string_type =
        resolve_import(&imports, "GetStringTypeA");
    const uint32_t lcmap_string =
        resolve_import(&imports, "LCMapStringA");
    const uint32_t enum_system_locales =
        resolve_import(&imports, "EnumSystemLocalesA");
    const uint32_t set_environment =
        resolve_import(&imports, "SetEnvironmentVariableA");

    invoke(&cpu, &memory, &dispatch, get_acp, 0u, NULL);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1251u);
    invoke(&cpu, &memory, &dispatch, get_oemcp, 0u, NULL);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 437u);
    invoke(&cpu, &memory, &dispatch, user_lcid, 0u, NULL);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x0419u);
    invoke(&cpu, &memory, &dispatch, system_lcid, 0u, NULL);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x0409u);
    invoke(&cpu, &memory, &dispatch, is_debugger, 0u, NULL);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);

    /* OSVERSIONINFOEXA: Windows 8 profile, with all optional fields cleared
     * except wProductType=VER_NT_WORKSTATION. */
    uint8_t version_buffer[OSVERSIONINFOEXA_BYTES];
    memset(version_buffer, 0xCC, sizeof(version_buffer));
    assert(stronghold_guest_write_bytes(
        &memory, VERSION_INFO_VA, version_buffer, sizeof(version_buffer)));
    write32(&memory, VERSION_INFO_VA, OSVERSIONINFOEXA_BYTES);
    const uint32_t version_args[1] = {VERSION_INFO_VA};
    invoke(&cpu, &memory, &dispatch, get_version, 1u, version_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(read32(&memory, VERSION_INFO_VA) == OSVERSIONINFOEXA_BYTES);
    assert(read32(&memory, VERSION_INFO_VA + 4u) == 6u);
    assert(read32(&memory, VERSION_INFO_VA + 8u) == 2u);
    assert(read32(&memory, VERSION_INFO_VA + 12u) == 9200u);
    assert(read32(&memory, VERSION_INFO_VA + 16u) == 2u);
    for (uint32_t i = 20u; i < 148u; ++i)
        assert(read8(&memory, VERSION_INFO_VA + i) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 148u) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 149u) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 150u) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 151u) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 152u) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 153u) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 154u) == 1u);
    assert(read8(&memory, VERSION_INFO_VA + 155u) == 0u);
    assert(context.tls_threads[0].last_error == 0u);

    /* Basic OSVERSIONINFOA is also a supported exact size. */
    write32(&memory, VERSION_INFO_VA, OSVERSIONINFOA_BYTES);
    invoke(&cpu, &memory, &dispatch, get_version, 1u, version_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(read32(&memory, VERSION_INFO_VA + 4u) == 6u);
    assert(read32(&memory, VERSION_INFO_VA + 8u) == 2u);

    /* Unsupported sizes fail closed with ERROR_INSUFFICIENT_BUFFER (122). */
    write32(&memory, VERSION_INFO_VA, OSVERSIONINFOA_BYTES - 1u);
    invoke(&cpu, &memory, &dispatch, get_version, 1u, version_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 122u);

    /* A null pointer is a Win32 invalid parameter, not an unchecked write. */
    const uint32_t null_version_args[1] = {0u};
    invoke(&cpu, &memory, &dispatch, get_version, 1u, null_version_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 87u);

    /* GetLocaleInfoA uses the guest ACP (1251) and returns NUL-inclusive
     * lengths. LOCALE_SNATIVELANGNAME for Russian is seven CP1251 bytes. */
    static const uint8_t russian_native_language[] = {
        0xF0u, 0xF3u, 0xF1u, 0xF1u, 0xEAu, 0xE8u, 0xE9u, 0x00u
    };
    const uint32_t locale_info_query[] = {
        0x0419u, 0x0004u, 0u, 0u
    };
    invoke(&cpu, &memory, &dispatch, get_locale_info, 4u, locale_info_query);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == sizeof(russian_native_language));

    const uint32_t locale_info_text[] = {
        0x0419u, 0x0004u, LOCALE_TEXT_VA,
        (uint32_t)sizeof(russian_native_language)
    };
    invoke(&cpu, &memory, &dispatch, get_locale_info, 4u, locale_info_text);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == sizeof(russian_native_language));
    uint8_t locale_text[sizeof(russian_native_language)] = {0};
    assert(stronghold_guest_read_bytes(
        &memory, LOCALE_TEXT_VA, locale_text, sizeof(locale_text)));
    assert(memcmp(locale_text, russian_native_language,
                  sizeof(locale_text)) == 0);

    /* LOCALE_RETURN_NUMBER returns a DWORD, not an ANSI decimal string. */
    const uint32_t locale_info_number[] = {
        0x0419u, 0x2000000Bu, LOCALE_TYPE_VA, sizeof(uint32_t)
    };
    invoke(&cpu, &memory, &dispatch, get_locale_info, 4u, locale_info_number);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == sizeof(uint32_t));
    assert(read32(&memory, LOCALE_TYPE_VA) == 1251u);

    const uint32_t locale_info_short[] = {
        0x0419u, 0x0004u, LOCALE_TEXT_VA, 2u
    };
    invoke(&cpu, &memory, &dispatch, get_locale_info, 4u, locale_info_short);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 122u);

    const uint32_t valid_russian[] = {0x0419u, 1u};
    invoke(&cpu, &memory, &dispatch, is_valid_locale, 2u, valid_russian);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    const uint32_t invalid_locale[] = {0x0407u, 1u};
    invoke(&cpu, &memory, &dispatch, is_valid_locale, 2u, invalid_locale);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);

    /* EnumSystemLocalesA calls a real guest stdcall callback with a temporary
     * NUL-terminated eight-hex-digit LCID string in guest heap memory. */
    locale_enum_callback_calls = 0u;
    locale_enum_callback_mask = 0u;
    locale_enum_stop_after = 0u;
    const uint32_t enum_supported_args[] = {
        LOCALE_ENUM_CALLBACK_VA, 2u /* LCID_SUPPORTED */
    };
    invoke(&cpu, &memory, &dispatch, enum_system_locales, 2u,
           enum_supported_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(locale_enum_callback_calls == 2u);
    assert(locale_enum_callback_mask == 3u);
    assert(context.tls_threads[0].last_error == 0u);

    /* dwFlags=0 defaults to LCID_SUPPORTED; FALSE from the callback stops
     * enumeration normally while EnumSystemLocalesA itself succeeds. */
    locale_enum_callback_calls = 0u;
    locale_enum_callback_mask = 0u;
    locale_enum_stop_after = 1u;
    const uint32_t enum_default_args[] = {
        LOCALE_ENUM_CALLBACK_VA, 0u
    };
    invoke(&cpu, &memory, &dispatch, enum_system_locales, 2u,
           enum_default_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(locale_enum_callback_calls == 1u);
    assert(locale_enum_callback_mask == 1u);

    locale_enum_stop_after = 0u;
    const uint32_t enum_bad_flags[] = {
        LOCALE_ENUM_CALLBACK_VA, 3u /* mutually exclusive LCID flags */
    };
    invoke(&cpu, &memory, &dispatch, enum_system_locales, 2u,
           enum_bad_flags);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 1004u);

    const uint32_t enum_null_callback[] = {0u, 2u};
    invoke(&cpu, &memory, &dispatch, enum_system_locales, 2u,
           enum_null_callback);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 87u);

    const uint32_t enum_unbound_callback[] = {
        LOCALE_ENUM_CALLBACK_VA + 4u, 2u
    };
    invoke(&cpu, &memory, &dispatch, enum_system_locales, 2u,
           enum_unbound_callback);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 127u);
    assert(guest_heap.block_count == 1u && guest_heap_blocks[0].free);

    /* CP1251 case folding must equate Russian uppercase/lowercase text. */
    static const uint8_t russian_upper[] = {
        0xD0u, 0xC5u, 0xD7u, 0xFCu, 0x00u /* РЕЧЬ */
    };
    static const uint8_t russian_lower[] = {
        0xF0u, 0xE5u, 0xF7u, 0xFCu, 0x00u /* речь */
    };
    assert(stronghold_guest_write_bytes(
        &memory, LOCALE_TEXT_VA, russian_upper, sizeof(russian_upper)));
    assert(stronghold_guest_write_bytes(
        &memory, LOCALE_TEXT_VA + 0x20u,
        russian_lower, sizeof(russian_lower)));
    const uint32_t compare_args[] = {
        0x0419u, 1u, LOCALE_TEXT_VA, UINT32_MAX,
        LOCALE_TEXT_VA + 0x20u, UINT32_MAX
    };
    invoke(&cpu, &memory, &dispatch, compare_string, 6u, compare_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 2u); /* CSTR_EQUAL */
    const uint32_t compare_bad_flags[] = {
        0x0419u, 0x80000000u, LOCALE_TEXT_VA, UINT32_MAX,
        LOCALE_TEXT_VA + 0x20u, UINT32_MAX
    };
    invoke(&cpu, &memory, &dispatch, compare_string, 6u, compare_bad_flags);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 1004u);

    /* GetStringTypeA returns one WORD per CP1251 byte, including NUL. */
    static const uint8_t classification_input[] = {
        0xC0u, 0xE0u, (uint8_t)'5', (uint8_t)'!', 0u
    };
    assert(stronghold_guest_write_bytes(
        &memory, LOCALE_TEXT_VA, classification_input,
        sizeof(classification_input)));
    const uint32_t classification_args[] = {
        0x0419u, 1u, LOCALE_TEXT_VA, UINT32_MAX, LOCALE_TYPE_VA
    };
    invoke(&cpu, &memory, &dispatch, get_string_type, 5u,
           classification_args);
    uint16_t classification[5] = {0};
    for (uint32_t i = 0u; i < 5u; ++i)
        assert(stronghold_guest_read16(
            &memory, LOCALE_TYPE_VA + i * 2u, &classification[i]));
    assert(classification[0] == 0x0101u); /* C1_ALPHA | C1_UPPER */
    assert(classification[1] == 0x0102u); /* C1_ALPHA | C1_LOWER */
    assert(classification[2] == 0x0084u); /* C1_DIGIT | C1_XDIGIT */
    assert(classification[3] == 0x0010u); /* C1_PUNCT */
    assert(classification[4] == 0x0020u); /* C1_CNTRL: NUL */

    /* LCMapStringA case conversion preserves the trailing NUL for cch=-1. */
    static const uint8_t russian_upper_pair[] = {
        0xA8u, 0xC6u, 0x00u /* ЁЖ */
    };
    assert(stronghold_guest_write_bytes(
        &memory, LOCALE_TEXT_VA, russian_upper_pair,
        sizeof(russian_upper_pair)));
    const uint32_t map_query[] = {
        0x0419u, 0x00000100u, LOCALE_TEXT_VA, UINT32_MAX, 0u, 0u
    };
    invoke(&cpu, &memory, &dispatch, lcmap_string, 6u, map_query);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 3u);
    const uint32_t map_lower[] = {
        0x0419u, 0x00000100u, LOCALE_TEXT_VA, UINT32_MAX,
        LOCALE_TYPE_VA, 3u
    };
    invoke(&cpu, &memory, &dispatch, lcmap_string, 6u, map_lower);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 3u);
    assert(read8(&memory, LOCALE_TYPE_VA) == 0xB8u);     /* ё */
    assert(read8(&memory, LOCALE_TYPE_VA + 1u) == 0xE6u); /* ж */
    assert(read8(&memory, LOCALE_TYPE_VA + 2u) == 0u);
    const uint32_t map_upper[] = {
        0x0419u, 0x00000200u, LOCALE_TYPE_VA, UINT32_MAX,
        LOCALE_TEXT_VA + 0x20u, 3u
    };
    invoke(&cpu, &memory, &dispatch, lcmap_string, 6u, map_upper);
    assert(read8(&memory, LOCALE_TEXT_VA + 0x20u) == 0xA8u);
    assert(read8(&memory, LOCALE_TEXT_VA + 0x21u) == 0xC6u);
    assert(read8(&memory, LOCALE_TEXT_VA + 0x22u) == 0u);

    /* 2024-01-02 03:04:06 UTC -> packed DOS date 0x5822/time 0x1883. */
    const uint64_t filetime_2024 = (
        (UINT64_C(1704164646) + UINT64_C(11644473600)) *
        UINT64_C(10000000));
    assert(stronghold_guest_write64(&memory, FILETIME_VA, filetime_2024));
    const uint32_t filetime_args[] = {
        FILETIME_VA, FAT_DATE_VA, FAT_TIME_VA
    };
    invoke(&cpu, &memory, &dispatch, file_time_to_dos, 3u, filetime_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    uint16_t dos_date = 0u, dos_time = 0u;
    assert(stronghold_guest_read16(&memory, FAT_DATE_VA, &dos_date));
    assert(stronghold_guest_read16(&memory, FAT_TIME_VA, &dos_time));
    assert(dos_date == 0x5822u);
    assert(dos_time == 0x1883u);

    /* FILETIME before the DOS epoch is rejected instead of wrapping. */
    assert(stronghold_guest_write64(&memory, FILETIME_VA, 0u));
    invoke(&cpu, &memory, &dispatch, file_time_to_dos, 3u, filetime_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 87u);

    /* Configured standard handles expose separate input/output console modes. */
    const uint32_t input_mode_args[] = {
        UINT32_C(0xFFFFFFF6), CONSOLE_MODE_VA
    };
    invoke(&cpu, &memory, &dispatch, get_console_mode, 2u, input_mode_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(read32(&memory, CONSOLE_MODE_VA) == 0x00C7u);

    const uint32_t output_mode_args[] = {
        UINT32_C(0xFFFFFFF5), CONSOLE_MODE_VA
    };
    invoke(&cpu, &memory, &dispatch, get_console_mode, 2u, output_mode_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(read32(&memory, CONSOLE_MODE_VA) == 0x0003u);

    const uint32_t invalid_console_type[] = {0x12345678u, CONSOLE_MODE_VA};
    invoke(&cpu, &memory, &dispatch, get_console_mode, 2u, invalid_console_type);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 87u);

    const uint32_t null_console_mode[] = {
        UINT32_C(0xFFFFFFF6), 0u
    };
    invoke(&cpu, &memory, &dispatch, get_console_mode, 2u, null_console_mode);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 87u);

    /* SetEnvironmentVariableA adds, updates case-insensitively and deletes
     * entries in the live double-NUL-terminated guest environment block. */
    static const char env_name[] = "STRONGHOLD_TEST_MODE";
    static const char env_name_mixed[] = "stronghold_test_mode";
    static const char env_value_first[] = "alpha";
    static const char env_value_second[] = "omega";
    assert(stronghold_guest_write_bytes(
        &memory, ENV_NAME_VA, env_name, sizeof(env_name)));
    assert(stronghold_guest_write_bytes(
        &memory, ENV_NAME_VA + 0x20u,
        env_name_mixed, sizeof(env_name_mixed)));
    assert(stronghold_guest_write_bytes(
        &memory, ENV_VALUE_VA, env_value_first, sizeof(env_value_first)));
    assert(stronghold_guest_write_bytes(
        &memory, ENV_VALUE_VA + 0x20u,
        env_value_second, sizeof(env_value_second)));
    const uint32_t set_env_first[] = {ENV_NAME_VA, ENV_VALUE_VA};
    invoke(&cpu, &memory, &dispatch, set_environment, 2u, set_env_first);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(context.environment_guest_va != 0u);
    assert(environment_has_entry(
        &memory, context.environment_guest_va, "STRONGHOLD_TEST_MODE=alpha"));

    const uint32_t set_env_update[] = {
        ENV_NAME_VA + 0x20u, ENV_VALUE_VA + 0x20u
    };
    invoke(&cpu, &memory, &dispatch, set_environment, 2u, set_env_update);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(environment_has_entry(
        &memory, context.environment_guest_va, "STRONGHOLD_TEST_MODE=omega"));
    assert(!environment_has_entry(
        &memory, context.environment_guest_va, "STRONGHOLD_TEST_MODE=alpha"));

    const uint32_t set_env_delete[] = {ENV_NAME_VA, 0u};
    invoke(&cpu, &memory, &dispatch, set_environment, 2u, set_env_delete);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(!environment_has_entry(
        &memory, context.environment_guest_va, "STRONGHOLD_TEST_MODE=omega"));

    puts("win32_hle_locale: PASS");
    return 0;
}
