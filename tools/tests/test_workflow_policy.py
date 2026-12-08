#!/usr/bin/env python3
"""Machine-check project workflow invariants that must not drift from REV.78."""
import json
import re
from pathlib import Path

workflow_path = Path(".github/workflows/fast-track.yml")
workflow = workflow_path.read_text(encoding="utf-8")
asset_workflow = Path(".github/workflows/asset-staging-tests.yml").read_text(encoding="utf-8")
main_source = Path("xbox360/main.c").read_text(encoding="utf-8")
cmake_source = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")

xref_script = Path("tools/tests/stronghold_hd_import_xref.py").read_text(encoding="utf-8")
xref_test = Path("tools/tests/test_stronghold_hd_import_xref.py").read_text(encoding="utf-8")
assert "LOCKED_STRONGHOLD_SHA256" in xref_script
assert "parse_iat_references" in xref_script and "parse_direct_callers" in xref_script
assert "RaiseException" in xref_test and "RtlUnwind" in xref_test

seh_script = Path("tools/tests/stronghold_hd_seh_semantics.py").read_text(encoding="utf-8")
seh_test = Path("tools/tests/test_stronghold_hd_seh_semantics.py").read_text(encoding="utf-8")
assert "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0" in seh_script
for seh_va in ("0x00537031", "0x0054CB5A", "0x00540F6B", "0x00549CF5",
               "0x005371F5", "0x00541046", "0x00549C5B"):
    assert seh_va in seh_script
assert "scope_entry_stride" in seh_script and "scope_entry_bias" in seh_script
assert "scope_info_source" in seh_script and "target_state_source" in seh_script
assert "dispatcher_context_parameter" in seh_script
assert "additional_stack_slot" in seh_script
assert "0x00549C90" in seh_script and "0x00549C93" in seh_script
assert "EnclosingLevel / previous try-state" in seh_script
assert "FilterFunc; nonzero skips termination callback" in seh_script
assert "HandlerAddress / FinallyFunc" in seh_script
assert "ExceptionCollidedUnwind" in seh_script
assert "UNWINDING | EXIT_UNWIND" in seh_script
assert "MSVC EH4-style" in seh_script

assert "test_exact_exception_handler_and_unwind_evidence" in seh_test
assert "test_changed_handler_or_unwind_instruction_fails" in seh_test
for workflow_text in (workflow, asset_workflow):
    assert '"tools/tests/stronghold_hd_seh_semantics.py"' in workflow_text
    assert '"tools/tests/test_stronghold_hd_seh_semantics.py"' in workflow_text
    assert "python3 tools/tests/test_stronghold_hd_seh_semantics.py" in workflow_text
assert '"tools/tests/stronghold_hd_import_xref.py"' in workflow
assert '"tools/tests/test_stronghold_hd_import_xref.py"' in workflow
assert '"tools/tests/stronghold_hd_import_xref.py"' in asset_workflow
assert '"tools/tests/test_stronghold_hd_import_xref.py"' in asset_workflow
assert "python3 tools/tests/test_stronghold_hd_import_xref.py" in workflow
assert "python3 tools/tests/test_stronghold_hd_import_xref.py" in asset_workflow
assert "\\\\" not in asset_workflow, "asset CI shell commands must not pass escaped continuation backslashes to the linker"
assert '"xbox360/recomp_cpu.c"' in asset_workflow
assert '"xbox360/tests/test_recomp_cpu.c"' in asset_workflow
assert "/tmp/test_recomp_cpu" in asset_workflow, "x86 arithmetic flag regression must run in asset CI"

recomp_cpu_header = Path("xbox360/recomp_cpu.h").read_text(encoding="utf-8")
recomp_cpu_source = Path("xbox360/recomp_cpu.c").read_text(encoding="utf-8")
assert "STRONGHOLD_X86_STATUS_ACCESS_VIOLATION" in recomp_cpu_header
for fs_api in (
    "stronghold_x86_fs_read8", "stronghold_x86_fs_read16",
    "stronghold_x86_fs_read32", "stronghold_x86_fs_write8",
    "stronghold_x86_fs_write16", "stronghold_x86_fs_write32",
):
    assert fs_api in recomp_cpu_header and fs_api in recomp_cpu_source
assert "stronghold_guest_memory_contains" in recomp_cpu_source
assert "cpu->fs_base" in recomp_cpu_source
runtime_header = Path("xbox360/win32_hle_runtime.h").read_text(encoding="utf-8")
runtime_source = Path("xbox360/win32_hle_runtime.c").read_text(encoding="utf-8")
runtime_test = Path("xbox360/tests/test_win32_hle_runtime.c").read_text(encoding="utf-8")
assert "uint8_t arena[0x4000u]" in runtime_test, "runtime test must provide guest space for its NT_TIB page"
assert "STRONGHOLD_WIN32_HLE_RUNTIME_TIB_BYTES = 0x1000u" in runtime_header
assert "STRONGHOLD_WIN32_HLE_RUNTIME_TIB_EXCEPTION_CHAIN_END = UINT32_MAX" in runtime_header
assert "stronghold_win32_hle_runtime_attach_tib" in runtime_header
assert "stronghold_guest_address_space_reserve" in runtime_source
assert "STRONGHOLD_GUEST_REGION_RUNTIME" in runtime_source
assert "cpu->fs_base = runtime->tib_guest_va" in runtime_source
assert "runtime.tib_address_reserved" in runtime_test
assert "stronghold_x86_fs_write32(&guest_cpu" in runtime_test
cpu_fs_test = Path("xbox360/tests/test_recomp_cpu.c").read_text(encoding="utf-8")
assert "test_fs_guest_memory" in cpu_fs_test
assert "STRONGHOLD_X86_STATUS_ACCESS_VIOLATION" in cpu_fs_test

seh_header = Path("xbox360/win32_seh.h").read_text(encoding="utf-8")
seh_source = Path("xbox360/win32_seh.c").read_text(encoding="utf-8")
seh_test = Path("xbox360/tests/test_win32_seh.c").read_text(encoding="utf-8")
assert "STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES = 128" in seh_header
assert "stronghold_win32_seh_walk_registration_chain" in seh_header and seh_source
assert "stronghold_x86_fs_read32(cpu, 0u, &frame_va)" in seh_source
assert "STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN" in seh_source
assert "STRONGHOLD_WIN32_SEH_WALK_TOO_DEEP" in seh_source
assert "stronghold_guest_memory_contains" in seh_source
assert "win32_seh: PASS" in seh_test
assert "Self-links" in seh_test and "backward links" in seh_test
assert "STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN" in seh_test
assert "CYCLE" not in seh_test
assert "STRONGHOLD_WIN32_SEH_WALK_CAPACITY" in seh_test
assert "STRONGHOLD_WIN32_SEH_WALK_ACCESS_VIOLATION" in seh_test
for workflow_text in (asset_workflow, workflow):
    assert '"xbox360/win32_seh.c"' in workflow_text
    assert '"xbox360/win32_seh.h"' in workflow_text
    assert '"xbox360/tests/test_win32_seh.c"' in workflow_text
assert "xbox360/guest_memory.c xbox360/recomp_cpu.c xbox360/win32_seh.c" in asset_workflow
assert "xbox360/guest_memory.c xbox360/recomp_cpu.c xbox360/win32_seh.c" in workflow
assert "/tmp/test_win32_seh" in asset_workflow
assert "/tmp/test_win32_seh_fast" in workflow
assert "xbox360/guest_memory.c xbox360/recomp_cpu.c xbox360/tests/test_recomp_cpu.c" in asset_workflow
assert "xbox360/guest_memory.c xbox360/recomp_cpu.c xbox360/tests/test_recomp_cpu.c" in workflow
assert "xbox360/guest_memory.c xbox360/recomp_cpu.c xbox360/recomp_dispatch.c" in asset_workflow
assert "xbox360/guest_memory.c xbox360/recomp_cpu.c xbox360/recomp_dispatch.c" in workflow
assert re.search(r"xbox360/guest_memory\.c xbox360/recomp_cpu\.c\s*\\\s*xbox360/tests/test_recomp_flags\.c", workflow)
assert '"xbox360/recomp_call.c"' in asset_workflow and '"xbox360/tests/test_recomp_call.c"' in asset_workflow
assert '"xbox360/win32_hle.c"' in asset_workflow and '"xbox360/tests/test_win32_hle.c"' in asset_workflow
assert "/tmp/test_recomp_call" in asset_workflow and "/tmp/test_win32_hle" in asset_workflow
assert '"xbox360/tests/test_recomp_dispatch.c"' in asset_workflow
assert "/tmp/test_recomp_dispatch" in asset_workflow, "guest generated-function dispatch regression must run in asset-stage"
assert '"xbox360/tests/test_win32_hle_heap.c"' in asset_workflow
assert "/tmp/test_win32_hle_heap" in asset_workflow, "Kernel32 heap/VirtualAlloc HLE must run in asset-stage regression"
assert '"xbox360/clock_hle.h"' in asset_workflow
assert '"xbox360/clock_hle.c"' in asset_workflow
assert '"xbox360/monotonic_clock.c"' in asset_workflow
assert '"xbox360/tests/test_clock_hle.c"' in asset_workflow
assert "/tmp/test_clock_hle" in asset_workflow, "clock/WinMM HLE regression must run in asset-stage CI"
assert '"xbox360/clock_hle.h"' in workflow
assert '"xbox360/clock_hle.c"' in workflow
assert '"xbox360/tests/test_clock_hle.c"' in workflow
assert "/tmp/test_clock_hle_fast" in workflow, "Stronghold HD clock/WinMM HLE must run in Fast Track"
assert "xbox360/monotonic_clock.c" in workflow
guest_dispatch_source = Path("xbox360/clock_hle.c").read_text(encoding="utf-8")
assert "stronghold_clock_hle_platform_monotonic_read" in guest_dispatch_source
assert "stronghold_clock_hle_guest_dispatch_timer" in guest_dispatch_source
registry_source = Path("xbox360/win32_hle_registry.c").read_text(encoding="utf-8")
assert "stronghold_clock_hle_" not in registry_source, "clock imports must remain isolated in the dedicated clock HLE binder"
assert "stronghold_clock_hle_bind_imports" in Path("xbox360/clock_hle.c").read_text(encoding="utf-8")
assert '"KERNEL32.dll", "CloseHandle", stronghold_win32_hle_close_handle' in registry_source
assert '"KERNEL32.dll", "SetStdHandle", stronghold_win32_hle_set_std_handle' in registry_source
assert '"KERNEL32.dll", "GetStdHandle", stronghold_win32_hle_get_std_handle' in registry_source
assert '"KERNEL32.dll", "GetCurrentProcess", stronghold_win32_hle_get_current_process' in registry_source
assert '"KERNEL32.dll", "GetModuleHandleA", stronghold_win32_hle_get_module_handle_a' in registry_source
assert '"KERNEL32.dll", "GetModuleFileNameA", stronghold_win32_hle_get_module_file_name_a' in registry_source
assert '"KERNEL32.dll", "LoadLibraryA", stronghold_win32_hle_load_library_a' in registry_source
assert '"KERNEL32.dll", "FreeLibrary", stronghold_win32_hle_free_library' in registry_source
assert '"GDI32.dll", "GetDeviceCaps", stronghold_gdi32_hle_get_device_caps' in registry_source
assert '"KERNEL32.dll", "SetCurrentDirectoryA", stronghold_win32_hle_set_current_directory_a' in registry_source
assert '"KERNEL32.dll", "GetStartupInfoA", stronghold_win32_hle_get_startup_info_a' in registry_source
registry_header = Path("xbox360/win32_hle_registry.h").read_text(encoding="utf-8")
export_count = re.search(
    r"STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS = (\d+)", registry_header
)
assert export_count is not None
registry_entries = [
    line for line in registry_source.splitlines()
    if line.lstrip().startswith("{")
    and re.search(r"stronghold_(?:win32|user32|ddraw|gdi32)_hle_", line)
]
assert len(registry_entries) == int(export_count.group(1))
# The regex-derived count above is authoritative; avoid a second stale literal.
registry_test = Path("xbox360/tests/test_win32_hle_registry.c").read_text(encoding="utf-8")
assert "CLOCK_STUB_BASE =" in registry_test
assert "STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS *" in registry_test
assert "0xF00002A0u" not in registry_test
hle_source = Path("xbox360/win32_hle.c").read_text(encoding="utf-8")
assert "void stronghold_win32_hle_get_module_file_name_a(" in hle_source
assert "static void finish_noarg_u32(\n    StrongholdX86CpuState *cpu, uint32_t value);" in hle_source
assert hle_source.index("finish_noarg_u32(") < hle_source.index("void stronghold_win32_hle_get_console_cp(")
assert "void stronghold_win32_hle_set_current_directory_a(" in hle_source
assert "void stronghold_win32_hle_get_startup_info_a(" in Path("xbox360/win32_hle.c").read_text(encoding="utf-8")

assert "const char *system_path;" in hle_source
assert "builtin_module_index_from_handle(args[0])" in hle_source
assert r'"C:\\Windows\\System32\\kernel32.dll"' in hle_source
module_filename_test = Path("xbox360/tests/test_win32_hle.c").read_text(encoding="utf-8")
assert "GetModuleFileNameA resolves resident HMODULEs" in module_filename_test
assert '"C:\\\\Windows\\\\System32\\\\kernel32.dll"' in module_filename_test
assert "ERROR_INSUFFICIENT_BUFFER" not in module_filename_test or "122u" in module_filename_test
assert "void stronghold_win32_hle_close_handle(" in Path("xbox360/win32_hle.c").read_text(encoding="utf-8")
assert "void stronghold_win32_hle_set_std_handle(" in Path("xbox360/win32_hle.c").read_text(encoding="utf-8")
assert "void stronghold_win32_hle_terminate_process(" in Path("xbox360/win32_hle.c").read_text(encoding="utf-8")
assert Path("xbox360/win32_hle.c").read_text(encoding="utf-8").count("void stronghold_win32_hle_terminate_process(") == 1
assert Path("xbox360/win32_hle.h").read_text(encoding="utf-8").count("void stronghold_win32_hle_terminate_process(") == 1
process_hle_test = Path("xbox360/tests/test_win32_hle.c").read_text(encoding="utf-8")
assert "TerminateProcess" in process_hle_test
assert "STRONGHOLD_WIN32_STATUS_PROCESS_EXIT" in process_hle_test
assert "get_last_error(&cpu)" in process_hle_test
assert all(f'"KERNEL32.dll", "{name}", stronghold_win32_hle_{handler}' in registry_source for name, handler in (
    ("CreateFileA", "create_file_a"),
    ("ReadFile", "read_file"),
    ("WriteFile", "write_file"),
    ("SetFilePointer", "set_file_pointer"),
    ("SetEndOfFile", "set_end_of_file"),
    ("FlushFileBuffers", "flush_file_buffers"),
    ("GetFileType", "get_file_type"),
))
file_hle_source = Path("xbox360/win32_hle.c").read_text(encoding="utf-8")
assert "void stronghold_win32_hle_create_file_a(" in file_hle_source
assert "void stronghold_win32_hle_read_file(" in file_hle_source
assert "void stronghold_win32_hle_write_file(" in file_hle_source
assert "void stronghold_win32_hle_set_file_pointer(" in file_hle_source
assert "void stronghold_win32_hle_set_end_of_file(" in file_hle_source
assert "void stronghold_win32_hle_flush_file_buffers(" in file_hle_source
assert "void stronghold_win32_hle_get_file_type(" in file_hle_source
file_hle_test = Path("xbox360/tests/test_win32_hle_file.c").read_text(encoding="utf-8")
assert "CreateDirectoryA" in file_hle_test
assert "183u" in file_hle_test
for find_api in ("FindFirstFileA", "FindNextFileA", "FindClose"):
    assert find_api in file_hle_test
assert "alpha.map" in file_hle_test and "beta.map" in file_hle_test
assert "ERROR_NO_MORE_FILES" in file_hle_test or "18u" in file_hle_test
assert "CreateFileA" in file_hle_test and "ReadFile" in file_hle_test
assert "WriteFile" in file_hle_test and "SetFilePointer" in file_hle_test
assert "WriteConsoleA" in file_hle_test
assert '"KERNEL32.dll", "WriteConsoleA", stronghold_win32_hle_write_console_a' in registry_source
assert "void stronghold_win32_hle_write_console_a(" in file_hle_source
assert "void stronghold_win32_hle_load_library_a(" in file_hle_source
assert "void stronghold_win32_hle_free_library(" in file_hle_source
assert "mss32.dll" in Path("xbox360/tests/test_win32_hle.c").read_text(encoding="utf-8")
assert "SetEndOfFile" in file_hle_test and "FlushFileBuffers" in file_hle_test
assert '"xbox360/tests/test_win32_hle_file.c"' in workflow
assert '"xbox360/tests/test_win32_hle_file.c"' in asset_workflow
assert "/tmp/test_win32_hle_file_fast" in workflow
assert "/tmp/test_win32_hle_file" in asset_workflow

# Keep the documented PE32 import coverage synchronized with the exact source
# import inventory and the two real HLE registration tables.
import_inventory_lines = Path(
    "docs/STRONGHOLD_HD_PE32_IMPORT_INVENTORY_2026-12-05.md"
).read_text(encoding="utf-8").splitlines()
in_complete_import_list = False
import_module = ""
guest_imports = set()
for line in import_inventory_lines:
    if line == "## Complete import list":
        in_complete_import_list = True
        continue
    if in_complete_import_list and line.startswith("## "):
        break
    if not in_complete_import_list:
        continue
    module_match = re.match(r"^### `([^`]+)`", line)
    if module_match:
        import_module = module_match.group(1).lower()
        continue
    if line.startswith("###"):
        import_module = ""
        continue
    if import_module:
        for imported_name in re.findall(r"`([^`]+)`", line):
            guest_imports.add((import_module, imported_name))
registry_pairs = {
    (module.lower(), name)
    for module, name in re.findall(
        r'\{\s*"([^"]+)",\s*"([^"]+)",\s*[A-Za-z0-9_]+\s*\}',
        registry_source
    )
}
clock_source = Path("xbox360/clock_hle.c").read_text(encoding="utf-8")
clock_pairs = {
    (module.lower(), name)
    for module, name in re.findall(
        r'\{\s*"(KERNEL32\.dll|WINMM\.dll)",\s*"([^"]+)"',
        clock_source
    )
}
registered_pairs = registry_pairs | clock_pairs
matched_imports = guest_imports & registered_pairs
assert len(guest_imports) == 185
assert len(registry_pairs) == int(export_count.group(1))
assert len(clock_pairs) == 9
assert len(registered_pairs) == 153
assert len(matched_imports) == 123
assert len(guest_imports - registered_pairs) == 62
matched_by_module = {
    module: sum(1 for imported_module, _ in matched_imports
                if imported_module == module)
    for module in (
        "KERNEL32.dll".lower(), "USER32.dll".lower(),
        "WINMM.dll".lower(), "DDRAW.dll".lower(), "GDI32.dll".lower()
    )
}
assert matched_by_module == {
    "kernel32.dll": 85, "user32.dll": 30,
    "winmm.dll": 6, "ddraw.dll": 1, "gdi32.dll": 1
}
assert "| **Total** | **185** | **123** | **123/185 (66.49%)** |" in Path(
    "docs/R2_10_WIN32_IMPORT_COVERAGE_2026-12-05.md"
).read_text(encoding="utf-8")

locale_exports = (
    ("GetACP", "get_acp"),
    ("GetOEMCP", "get_oemcp"),
    ("GetUserDefaultLCID", "get_user_default_lcid"),
    ("GetSystemDefaultLCID", "get_system_default_lcid"),
    ("GetLocaleInfoA", "get_locale_info_a"),
    ("IsValidLocale", "is_valid_locale"),
    ("CompareStringA", "compare_string_a"),
    ("GetStringTypeA", "get_string_type_a"),
    ("LCMapStringA", "lcmap_string_a"),
    ("FileTimeToDosDateTime", "file_time_to_dos_date_time"),
    ("GetConsoleMode", "get_console_mode"),
    ("SetEnvironmentVariableA", "set_environment_variable_a"),
    ("EnumSystemLocalesA", "enum_system_locales_a"),
    ("TerminateProcess", "terminate_process"),
    ("CreateDirectoryA", "create_directory_a"),
    ("FindFirstFileA", "find_first_file_a"),
    ("FindNextFileA", "find_next_file_a"),
    ("FindClose", "find_close"),
    ("GetVersionExA", "get_version_ex_a"),
    ("IsDebuggerPresent", "is_debugger_present"),
)
for export_name, handler in locale_exports:
    assert f'"KERNEL32.dll", "{export_name}", stronghold_win32_hle_{handler}' in registry_source
    assert f"void stronghold_win32_hle_{handler}(" in file_hle_source
locale_hle_test = Path("xbox360/tests/test_win32_hle_locale.c").read_text(encoding="utf-8")
assert "1251u" in locale_hle_test and "437u" in locale_hle_test
assert "0x0419u" in locale_hle_test and "0x0409u" in locale_hle_test
assert "OSVERSIONINFOA_BYTES = 148u" in locale_hle_test
assert "OSVERSIONINFOEXA_BYTES = 156u" in locale_hle_test
assert "GetVersionExA" in locale_hle_test and "IsDebuggerPresent" in locale_hle_test
for name in ("GetLocaleInfoA", "IsValidLocale", "CompareStringA", "GetStringTypeA", "LCMapStringA"):
    assert name in locale_hle_test
assert "FileTimeToDosDateTime" in locale_hle_test
assert "0x5822u" in locale_hle_test and "0x1883u" in locale_hle_test
assert '"KERNEL32.dll", "GetConsoleMode", stronghold_win32_hle_get_console_mode' in registry_source
assert "void stronghold_win32_hle_get_console_mode(" in file_hle_source
assert "GetConsoleMode" in locale_hle_test
assert "EnumSystemLocalesA" in locale_hle_test
assert "LCID_SUPPORTED" in locale_hle_test
assert "STRONGHOLD_TEST_MODE=alpha" in locale_hle_test
assert "STRONGHOLD_TEST_MODE=omega" in locale_hle_test
assert "SetEnvironmentVariableA" in locale_hle_test
process_hle_test = Path("xbox360/tests/test_win32_hle.c").read_text(encoding="utf-8")
assert "stronghold_win32_hle_terminate_process" in process_hle_test
assert Path("xbox360/win32_hle.h").read_text(encoding="utf-8").count("void stronghold_win32_hle_terminate_process(") == 1, "TerminateProcess declaration must be unique"
assert file_hle_source.count("void stronghold_win32_hle_terminate_process(") == 1, "TerminateProcess definition must be unique"
assert "0x13572468u" in process_hle_test
assert "LOCALE_SNATIVELANGNAME" in locale_hle_test and "russian_native_language[]" in locale_hle_test
assert "CP1251" in locale_hle_test or "0x0419u" in locale_hle_test
assert '"xbox360/tests/test_win32_hle_locale.c"' in workflow
assert '"xbox360/tests/test_win32_hle_locale.c"' in asset_workflow
assert "/tmp/test_win32_hle_locale_fast" in workflow
assert "/tmp/test_win32_hle_locale" in asset_workflow
assert '"xbox360/tests/test_win32_hle_sleep.c"' in workflow
assert '"xbox360/tests/test_win32_hle_sleep.c"' in asset_workflow
assert "/tmp/test_win32_hle_sleep_fast" in workflow
assert "/tmp/test_win32_hle_sleep" in asset_workflow
sleep_hle_test = Path("xbox360/tests/test_win32_hle_sleep.c").read_text(encoding="utf-8")
assert "stronghold_win32_hle_set_delay_ms" in sleep_hle_test
assert "stronghold_win32_hle_set_yield" in sleep_hle_test
assert "SleepEx" in sleep_hle_test and "SwitchToThread" in sleep_hle_test
user32_hle_source = Path("xbox360/user32_hle.c").read_text(encoding="utf-8")
user32_hle_test = Path("xbox360/tests/test_user32_hle.c").read_text(encoding="utf-8")
assert "stronghold_user32_hle_register_class_a(" in user32_hle_source
assert "stronghold_user32_hle_create_window_ex_a(" in user32_hle_source
assert "stronghold_user32_hle_get_message_a(" in user32_hle_source
assert "stronghold_user32_hle_dispatch_message_a(" in user32_hle_source
assert "queue_message(" in user32_hle_source
assert "find_class_by_atom(" in user32_hle_source
assert "'\\0'" in user32_hle_source
assert "stronghold_user32_hle_register_class_a(&cpu)" in user32_hle_test
assert "stronghold_user32_hle_create_window_ex_a(&cpu)" in user32_hle_test
assert "stronghold_user32_hle_get_message_a(&cpu)" in user32_hle_test
assert "stronghold_user32_hle_post_quit_message(&cpu)" in user32_hle_test

assert "void stronghold_gdi32_hle_get_device_caps(" in user32_hle_source
assert "USER32_SCREEN_HDC" in user32_hle_source
assert "GDI32_HORZRES" in user32_hle_source and "GDI32_VERTRES" in user32_hle_source
assert "GDI32_BITSPIXEL" in user32_hle_source and "GDI32_PLANES" in user32_hle_source
assert "stronghold_gdi32_hle_get_device_caps(&cpu)" in user32_hle_test
assert "UINT32_MAX, 96u, 96u, 0u" in user32_hle_test
assert '"xbox360/tests/test_user32_hle.c"' in workflow
assert '"xbox360/tests/test_user32_hle.c"' in asset_workflow
assert "/tmp/test_user32_hle_fast" in workflow
assert "/tmp/test_user32_hle" in asset_workflow
assert "stronghold_win32_hle_sleep(" in file_hle_source
assert "stronghold_win32_hle_sleep_ex(" in file_hle_source
assert "stronghold_win32_hle_switch_to_thread(" in file_hle_source
assert "KeDelayExecutionThread" not in file_hle_source
assert "context->delay_ms" in file_hle_source
assert "stronghold_win32_hle_set_delay_ms(" in file_hle_source
platform_file_source = Path("xbox360/platform_file.c").read_text(encoding="utf-8")
assert "bool stronghold_platform_delay_ms(" in platform_file_source
assert "KeDelayExecutionThread(" in platform_file_source
assert "return NT_SUCCESS(KeDelayExecutionThread(0u, 0u, &interval));" in platform_file_source
platform_file_test = Path("xbox360/tests/test_platform_file_xsdk.c").read_text(encoding="utf-8")
for operation in (
    "stronghold_platform_win32_file_open",
    "stronghold_platform_win32_file_read",
    "stronghold_platform_win32_file_write",
    "stronghold_platform_win32_file_set_size",
    "stronghold_platform_win32_file_flush",
    "stronghold_platform_win32_file_close",
):
    assert f"bool {operation}(" in platform_file_source
    assert operation in platform_file_test
assert "NtCreateFile(" in platform_file_source
assert "NtReadFile(" in platform_file_source
assert "NtWriteFile(" in platform_file_source
assert "NtSetInformationFile(" in platform_file_source
assert "NtFlushBuffersFile(" in platform_file_source
assert '"xbox360/tests/test_platform_file_xsdk.c"' in workflow
assert '"xbox360/tests/test_platform_file_xsdk.c"' in asset_workflow
assert '"xbox360/tests/fakes/xsdk/kernel.h"' in workflow
assert '"xbox360/tests/fakes/xsdk/kernel.h"' in asset_workflow
assert "/tmp/test_platform_file_xsdk_fast" in workflow
assert "/tmp/test_platform_file_xsdk" in asset_workflow
platform_test_command = "\n".join(
    line for workflow_text in (workflow, asset_workflow)
    for line in workflow_text.splitlines()
    if "test_platform_file_xsdk.c" in line or
       "win32_imports.c" in line or
       "win32_hle_registry.c" in line or
       "platform_file.c" in line
)
assert "xbox360/win32_imports.c" in asset_workflow
assert "xbox360/win32_hle_registry.c" in asset_workflow
assert "xbox360/win32_imports.c" in workflow
assert "xbox360/win32_hle_registry.c" in workflow
assert '"xbox360/user32_hle.c"' in asset_workflow
assert '"xbox360/user32_hle.c"' in workflow
for workflow_text in (workflow, asset_workflow):
    registry_compile_lines = [
        line for line in workflow_text.splitlines()
        if "xbox360/win32_hle_registry.c" in line and '"' not in line
    ]
    assert registry_compile_lines
    assert all("xbox360/user32_hle.c" in line for line in registry_compile_lines), (
        "every host HLE registry link must include its native USER32 callback definitions"
    )
assert "invoke_guest_import" in platform_file_test
assert "resolve_guest_import" in platform_file_test
assert "CreateFileA" in platform_file_test and "ReadFile" in platform_file_test
assert "CloseHandle" in platform_file_test
assert "stronghold_platform_bind_win32_hle_file_ops(&guest_hle)" in platform_file_test
assert "stronghold_guest_read_bytes" in Path("xbox360/guest_memory.c").read_text(encoding="utf-8")
assert "stronghold_guest_write_bytes" in Path("xbox360/guest_memory.c").read_text(encoding="utf-8")
resource_lift = Path("xbox360/stronghold_hd_resource_lifts.c").read_text(encoding="utf-8")
resource_test = Path("xbox360/tests/test_stronghold_hd_resource_lifts.c").read_text(encoding="utf-8")
assert "stronghold_hd_lift_005357E1" in resource_lift
assert "stronghold_hd_lift_00535878" in resource_lift
assert "HD_HANDLE_COUNT_VA = 0x016420C8u" in resource_lift
assert "HD_HANDLE_PAGES_VA = 0x016420E0u" in resource_lift
assert "handle == UINT32_MAX" in resource_lift
assert "active HD slot whose stored HANDLE" in resource_test
assert "cpu->gpr[STRONGHOLD_X86_EAX] = 0u;" in resource_lift
assert "HD_CLOSE_HANDLE_IAT_VA = 0x0055207Cu" in resource_lift
assert "HD_ENGINE_INVALID_HANDLE_LAST_ERROR = 9u" in resource_lift
assert "stronghold_guest_write8(" in resource_lift
resource_test = Path("xbox360/tests/test_stronghold_hd_resource_lifts.c").read_text(encoding="utf-8")
assert "last_error == 9u" in resource_test
assert "last_error == 6u" in resource_test
assert "stronghold_hd_lift_00535878" in resource_test
assert "CloseHandle" in resource_test and "SetStdHandle" in resource_test
assert '"xbox360/stronghold_hd_resource_lifts.c"' in workflow
assert '"xbox360/stronghold_hd_resource_lifts.c"' in asset_workflow
assert '"xbox360/tests/test_stronghold_hd_resource_lifts.c"' in workflow
assert '"xbox360/tests/test_stronghold_hd_resource_lifts.c"' in asset_workflow
assert "/tmp/test_stronghold_hd_resource_lifts_fast" in workflow
assert "/tmp/test_stronghold_hd_resource_lifts" in asset_workflow
asset_registry_build = asset_workflow.split("-o /tmp/test_win32_hle_registry", 1)[0][-900:]
assert "xbox360/clock_hle.c" in asset_registry_build
assert "xbox360/monotonic_clock.c" in asset_registry_build
fast_registry_build = workflow.split("-o /tmp/test_win32_hle_registry_fast", 1)[0][-900:]
assert "xbox360/clock_hle.c" in fast_registry_build
assert "xbox360/monotonic_clock.c" in fast_registry_build
assert "stronghold_x86_push32" in guest_dispatch_source
assert "synthetic_return_va" in guest_dispatch_source
clock_test_source = Path("xbox360/tests/test_clock_hle.c").read_text(encoding="utf-8")
assert "test_guest_timer_callback" in clock_test_source
assert "STRONGHOLD_RECOMP_DISPATCH_OK" in clock_test_source
assert '"docs/STRONGHOLD_HD_WINMM_CLOCK_HLE_V1.md"' in workflow

expected_concurrency = (
    "concurrency:\n"
    "  group: stronghold-fast-track-v5-${{ github.head_ref || github.ref_name }}\n"
    "  cancel-in-progress: false\n"
)
assert expected_concurrency in workflow, "REV.78 must preserve active CI runs across new pushes"
assert "cancel-in-progress: true" not in workflow, "new push must not cancel an active evidence run"
assert "python3 tools/tests/test_workflow_policy.py" in workflow
assert "\\\\" not in workflow, "shell commands must not pass escaped continuation backslashes to the linker"
assert 'name: "K4 DIAGNOSTIC — pinned XSDK + SDL-xenon controller XEX"' in workflow
assert "cmake --build build-k4 --target StrongholdK4" in workflow
assert "inspect_xex2.py build-k4/StrongholdK4.xex" in workflow
assert "run_k4_diagnostic:" in workflow
assert "default: false" in workflow
assert "inputs.run_k4_diagnostic" in workflow
k4_job = workflow.split("  k4-diagnostic:", 1)[1].split("  build:", 1)[0]
assert "inputs.run_k4_diagnostic" in k4_job
assert "sparse-checkout-cone-mode: true" in k4_job
k4_sparse_block = k4_job.split("sparse-checkout: |", 1)[1].split("sparse-checkout-cone-mode:", 1)[0]
k4_sparse_paths = [line.strip() for line in k4_sparse_block.splitlines() if line.strip()]
assert k4_sparse_paths == ["README.md", "xbox360", "game", "tools/release"], k4_sparse_paths
paths_manifest = json.loads(Path("paths.yaml").read_text(encoding="utf-8"))
k4_checkout = next(item for item in paths_manifest["checkouts"] if item["index"] == 3)
assert k4_checkout["paths"] == k4_sparse_paths, (k4_checkout["paths"], k4_sparse_paths)
assert "ARHIVE/" not in k4_job and "private-assets" not in k4_job
assert "pull_request:\n    branches: [main]" in workflow, "MAP probe PRs must execute the full Fast Track"
assert '"tools/research/map_corpus_probe.c"' in workflow
assert "-fanalyzer -Ixbox360" in workflow
assert "xbox360/third_party/zlib_blast/blast.c -o /tmp/blast_probe.o" in workflow
assert "/tmp/map_corpus_probe.o /tmp/map_directory_probe.o" in workflow
assert "/tmp/map_section_stats.o /tmp/blast_probe.o" in workflow
assert "tools/research/map_section_stats.c" in workflow
assert "tools/research/test_map_section_stats.c" in workflow
assert "tools/tests/test_map_corpus_probe.py" in workflow
assert "python3 tools/tests/test_map_corpus_probe.py /tmp/map_corpus_probe_fast" in workflow
assert '"xbox360/map_gm1_draw_list.c"' in workflow
assert '"xbox360/tests/test_map_gm1_draw_list.c"' in workflow
assert "/tmp/test_map_gm1_draw_list_fast" in workflow, "typed MAP-to-GM1 draw-list regression must run in Fast Track"
assert '"xbox360/tests/test_map_gm1_crosswalk.c"' in workflow
assert "/tmp/test_map_gm1_crosswalk_fast" in workflow, "GM1 resource descriptor regression must run in Fast Track"
assert '"xbox360/map_gm1_catalog.c"' in workflow
assert '"xbox360/tests/test_map_gm1_catalog.c"' in workflow
assert "/tmp/test_map_gm1_catalog_fast" in workflow, "GM1 record/multipart catalog regression must run in Fast Track"
assert '"xbox360/tests/test_map_gm1_binding.c"' in workflow
assert "/tmp/test_map_gm1_binding_fast" in workflow
assert '"xbox360/tests/test_map_gm1_placement.c"' in workflow
assert "/tmp/test_map_gm1_placement_fast" in workflow
assert '"xbox360/tests/test_map_gm1_scene.c"' in workflow
assert "/tmp/test_map_gm1_scene_fast" in workflow
assert '"xbox360/map_gm1_scene_store.c"' in workflow
assert '"xbox360/map_gm1_scene_store.h"' in workflow
assert '"xbox360/tests/test_map_gm1_scene_store.c"' in workflow
assert "/tmp/test_map_gm1_scene_store_fast" in workflow
assert '"xbox360/map_gm1_scene_store.c"' in asset_workflow
assert '"xbox360/map_gm1_scene_store.h"' in asset_workflow
assert '"xbox360/tests/test_map_gm1_scene_store.c"' in asset_workflow
assert "/tmp/test_map_gm1_scene_store" in asset_workflow
assert "map_gm1_scene_store.c" in cmake_source
assert "stronghold_map_gm1_scene_store_replace" in main_source
assert "stronghold_map_gm1_scene_store_clear" in main_source
assert "GM1 scene store: retained=%u/%u" in main_source
assert '"xbox360/map_world.c"' in workflow and '"xbox360/map_world.h"' in workflow
assert '"xbox360/tests/test_map_world.c"' in workflow
assert '"xbox360/map_world.c"' in asset_workflow and '"xbox360/map_world.h"' in asset_workflow
assert '"xbox360/tests/test_map_world.c"' in asset_workflow
assert "xbox360/map_directory.c xbox360/map_tiles.c xbox360/map_world.c" in workflow
assert "xbox360/map_directory.c xbox360/map_tiles.c xbox360/map_world.c" in asset_workflow
assert "build/test_map_world" in workflow
assert "/tmp/test_map_world" in asset_workflow
assert "map_world.c" in Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "xbox360/map_gm1_terrain_atlas.c" in workflow
assert "xbox360/tests/test_map_gm1_terrain_atlas.c" in workflow
assert "/tmp/test_map_gm1_terrain_atlas_fast" in workflow
assert "xbox360/map_gm1_terrain_atlas.c" in asset_workflow
assert "xbox360/tests/test_map_gm1_terrain_atlas.c" in asset_workflow
assert "/tmp/test_map_gm1_terrain_atlas" in asset_workflow
assert '"xbox360/pe32_image.c"' in workflow
assert '"xbox360/tests/test_pe32_image.c"' in workflow
assert '"xbox360/win32_imports.c"' in workflow
assert '"xbox360/win32_imports.h"' in workflow
assert '"xbox360/tests/test_win32_imports.c"' in workflow
assert "xbox360/win32_imports.c" in workflow.split("test_pe32_image_fast")[0], "PE32 IAT test must link Win32 import resolver"
assert "xbox360/guest_address_space.c" in workflow.split("test_pe32_image_fast")[0], "PE32 test must link guest VA reservation module"
assert '"xbox360/ddraw_hle.c"' in asset_workflow
assert '"xbox360/ddraw_hle.c"' in workflow
assert all(
    "xbox360/ddraw_hle.c" in line
    for workflow_text in (workflow, asset_workflow)
    for line in workflow_text.splitlines()
    if "xbox360/win32_hle_registry.c" in line and '"' not in line
), "every HLE registry link must include its DirectDraw callbacks"
assert '"xbox360/x87.c"' in asset_workflow and "xbox360/tests/test_x87.c" in asset_workflow
assert '"xbox360/x87.c"' in workflow and '"xbox360/tests/test_x87.c"' in workflow
assert "/tmp/test_x87" in asset_workflow and "/tmp/test_x87_fast" in workflow
assert "xbox360/guest_address_space.c" in asset_workflow.split("test_pe32_image")[0], "asset-stage PE32 test must link guest VA reservation module"
assert "/tmp/test_pe32_image_fast" in workflow, "PE32 guest image/import regression must run in Fast Track"
pe_test_source = Path("xbox360/tests/test_pe32_image.c").read_text(encoding="utf-8")
assert pe_test_source.count("static void test_reserved_map_success_and_collision_rejection(") == 1
assert pe_test_source.count("static void test_reserved_map_rolls_back_after_mapper_rejection(") == 1
assert "tools/experimental/pcrecomp_abi/stronghold_hd_leaf_0054AAC5.c" in workflow
assert "tools/experimental/pcrecomp_abi/tests/test_stronghold_hd_leaf_0054AAC5.c" in workflow
assert "/tmp/test_stronghold_hd_leaf_fast" in workflow, "first Stronghold HD integer leaf must run as a host-only regression"
assert all(f"/tmp/test_stronghold_hd_lift_{va}_fast" in workflow for va in (
    "00401000", "0045A3D0", "0045A5E0", "0045A5F0", "00459F10", "0045A000", "00401040", "0045B110", "0045B140", "0054AAC5", "00548970", "0045AB10", "0045AB50", "0046B2B0", "0046B2D0", "0046B450"
)), "all byte-verified Stronghold HD leaf lifts must run in Fast Track"
assert '"xbox360/tests/test_stronghold_hd_lift_00401000.c"' in workflow
assert '"xbox360/tests/test_stronghold_hd_lift_00401000.c"' in asset_workflow
assert "/tmp/test_stronghold_hd_lift_00401000_fast" in workflow
assert "/tmp/test_stronghold_hd_lift_00401000" in asset_workflow
assert '"xbox360/tests/test_stronghold_hd_lift_00459F10.c"' in workflow
assert '"xbox360/tests/test_stronghold_hd_lift_00459F10.c"' in asset_workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0045B110.c"' in workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0045B110.c"' in asset_workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0045B140.c"' in workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0045B140.c"' in asset_workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0046B2B0.c"' in workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0046B2B0.c"' in asset_workflow
assert 'xbox360/tests/test_stronghold_hd_lift_0046B2B0.c' in workflow
assert 'xbox360/tests/test_stronghold_hd_lift_0046B2B0.c' in asset_workflow
assert "/tmp/test_stronghold_hd_lift_0046B2B0_fast" in workflow
assert "/tmp/test_stronghold_hd_lift_0046B2B0" in asset_workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0046B2D0.c"' in workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0046B2D0.c"' in asset_workflow
assert 'xbox360/tests/test_stronghold_hd_lift_0046B2D0.c' in workflow
assert 'xbox360/tests/test_stronghold_hd_lift_0046B2D0.c' in asset_workflow
assert "/tmp/test_stronghold_hd_lift_0046B2D0_fast" in workflow
assert "/tmp/test_stronghold_hd_lift_0046B2D0" in asset_workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0046B450.c"' in workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0046B450.c"' in asset_workflow
assert 'xbox360/tests/test_stronghold_hd_lift_0046B450.c' in workflow
assert 'xbox360/tests/test_stronghold_hd_lift_0046B450.c' in asset_workflow
assert "/tmp/test_stronghold_hd_lift_0046B450_fast" in workflow
assert "/tmp/test_stronghold_hd_lift_0046B450" in asset_workflow
assert '"xbox360/tests/test_stronghold_hd_lift_00548970.c"' in workflow
assert '"xbox360/tests/test_stronghold_hd_lift_00548970.c"' in asset_workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0045AB10.c"' in workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0045AB10.c"' in asset_workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0045AB50.c"' in workflow
assert '"xbox360/tests/test_stronghold_hd_lift_0045AB50.c"' in asset_workflow
assert "/tmp/test_stronghold_hd_lift_0045AB50_fast" in workflow
assert "/tmp/test_stronghold_hd_lift_0045AB50" in asset_workflow
assert "/tmp/test_stronghold_hd_lift_0045AB10_fast" in workflow
assert "/tmp/test_stronghold_hd_lift_0045AB10" in asset_workflow
assert "/tmp/test_stronghold_hd_lift_00548970_fast" in workflow
assert "/tmp/test_stronghold_hd_lift_00548970" in asset_workflow
assert "/tmp/test_stronghold_hd_lift_0045B140_fast" in workflow
assert "/tmp/test_stronghold_hd_lift_0045B140" in asset_workflow
assert '"xbox360/tests/test_stronghold_hd_lift_00467F70.c"' in workflow
assert '"xbox360/tests/test_stronghold_hd_lift_00467F70.c"' in asset_workflow
assert "/tmp/test_stronghold_hd_lift_00467F70_fast" in workflow
assert "/tmp/test_stronghold_hd_lift_00467F70" in asset_workflow
assert '"docs/STRONGHOLD_HD_AUDIO_CALLBACK_LIFT_V1.md"' in workflow
assert '"docs/STRONGHOLD_HD_AUDIO_CALLBACK_LIFT_V1.md"' in asset_workflow
def compile_command_before_source(
    workflow_text: str,
    run_start: int,
    source_path: str,
    output_path: str,
) -> str:
    """Return the compiler invocation that owns a source operand in a run block.

    Fast Track uses gcc while the lighter asset-stage job uses cc. Looking up
    the first source-path occurrence in the whole YAML can accidentally select
    the paths filter instead of the shell command, so both lookups are scoped
    to the run block and the nearest preceding compiler command.
    """
    source_start = workflow_text.index(source_path, run_start)
    compile_starts = (
        workflow_text.rfind("gcc -std=c17", run_start, source_start),
        workflow_text.rfind("cc -std=c17", run_start, source_start),
    )
    command_start = max(compile_starts)
    if command_start < run_start:
        raise AssertionError(
            f"no gcc/cc C17 compile command found before {source_path}"
        )
    output_start = workflow_text.index(output_path, source_start)
    if output_start <= command_start:
        raise AssertionError(f"invalid output boundary for {source_path}")
    command = workflow_text[command_start:output_start]
    if source_path not in command:
        raise AssertionError(f"{source_path} is not in the selected compile command")
    # Callers use "\\n".join(...) for policy assertions, so return lines,
    # matching the former splitlines-based extraction contract.
    return command.splitlines()


audio_fast_run_start = workflow.index("run: |")
audio_fast_command = compile_command_before_source(
    workflow, audio_fast_run_start,
    "xbox360/tests/test_stronghold_hd_lift_00467F70.c",
    "-o /tmp/test_stronghold_hd_lift_00467F70_fast",
)
audio_asset_run_start = asset_workflow.index("run: |")
audio_asset_command = compile_command_before_source(
    asset_workflow, audio_asset_run_start,
    "xbox360/tests/test_stronghold_hd_lift_00467F70.c",
    "-o /tmp/test_stronghold_hd_lift_00467F70",
)
assert "xbox360/recomp_dispatch.c" in "\n".join(audio_fast_command)
assert "xbox360/recomp_dispatch.c" in "\n".join(audio_asset_command)
assert all(source in "\n".join(audio_fast_command) for source in (
    "xbox360/guest_heap.c", "xbox360/win32_imports.c",
    "xbox360/win32_hle.c", "xbox360/win32_hle_registry.c",
    "xbox360/stronghold_hd_resource_lifts.c",
))
assert all(source in "\n".join(audio_asset_command) for source in (
    "xbox360/guest_heap.c", "xbox360/win32_imports.c",
    "xbox360/win32_hle.c", "xbox360/win32_hle_registry.c",
    "xbox360/stronghold_hd_resource_lifts.c",
))
audio_callback_lift = Path("xbox360/stronghold_hd_lifts.c").read_text(encoding="utf-8")
assert "stronghold_hd_lift_00467F70" in audio_callback_lift
assert "STRONGHOLD_HD_AIL_SAMPLE_STATUS_IAT" in audio_callback_lift
assert "0x00552300" in audio_callback_lift
assert "AIL_end_sample" in audio_callback_lift
assert "0x005522D8" not in audio_callback_lift
assert "stronghold_x86_call32(cpu, cpu->memory, target_va)" in audio_callback_lift
assert "dispatch->entries[i].function(cpu)" in audio_callback_lift
assert "cpu->eip != return_va" in audio_callback_lift
audio_callback_test = Path("xbox360/tests/test_stronghold_hd_lift_00467F70.c").read_text(encoding="utf-8")
assert "fixture.sample_status = 4u" in audio_callback_test
assert "AIL_END_SAMPLE_STUB_VA" in audio_callback_test
assert "audio_end_sample" in audio_callback_test
assert "0x00552300" in audio_callback_test
assert "AIL_STOP_STUB_VA" not in audio_callback_test
assert "stronghold_hd_lift_00535878" in audio_callback_test
assert "audio_release_handle" not in audio_callback_test
assert "HD_HANDLE_COUNT_VA" in audio_callback_test and "HD_HANDLE_PAGES_VA" in audio_callback_test
assert "fixture.sample_status = 2u" in audio_callback_test
assert "unresolved Mss32" in audio_callback_test or "0x00A20000u" in audio_callback_test
assert "/tmp/test_stronghold_hd_lift_0045B110_fast" in workflow
assert "/tmp/test_stronghold_hd_lift_0045B110" in asset_workflow
gate_a_checkout = workflow.split('name: "GATE-A BUILD — host tests then XEX2"', 1)[1].split("sparse-checkout-cone-mode:", 1)[0]
assert "tools/experimental/pcrecomp_abi" in gate_a_checkout
assert "third_party/pcrecomp" in gate_a_checkout, "GATE-A must sparse-checkout the vendored pcrecomp sources it syntax-checks"
assert "tools/requirements-pcrecomp.txt" in gate_a_checkout
assert "docs" in gate_a_checkout, "GATE-A must include the import audit documents read by the workflow policy test"
cpu_header = Path("xbox360/recomp_cpu.h").read_text(encoding="utf-8")
assert "uint8_t x87_raw[8][10]" in cpu_header and "double st[8]" not in cpu_header
cmake_sources = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8").split("set(STRONGHOLD_SOURCES", 1)[1].split(")", 1)[0]
assert all(name in cmake_sources for name in (
    "pe32_bootstrap.c", "pe32_image.c", "pe32_loader.c", "recomp_cpu.c", "recomp_call.c",
    "recomp_dispatch.c", "win32_imports.c", "win32_hle.c",
    "win32_hle_registry.c", "win32_hle_runtime.c", "clock_hle.c",
    "win32_seh.c", "platform_file.c",
)), "production XEX must link the real PE32/recompiler/HLE runtime modules"
main_source = Path("xbox360/main.c").read_text(encoding="utf-8")
assert not re.search(
    r"\bstronghold_pe32_bootstrap_(?:init|load|step)\s*\(", main_source
), "guest PE32 execution must remain dormant until the original entrypoint and HLE ABI gates close"
cmake_target = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "target_compile_definitions(StrongholdHD PRIVATE STRONGHOLD_XSDK_TARGET=1)" in cmake_target, "production XEX must enable Xenon-specific HLE services"
hle_source = Path("xbox360/win32_hle.c").read_text(encoding="utf-8")
assert '#if defined(STRONGHOLD_XSDK_TARGET)\n#include "xsdk/kernel.h"\n#endif' in hle_source
assert "KeDelayExecutionThread" not in hle_source
assert "context->delay_ms" in hle_source
assert "stronghold_win32_hle_set_delay_ms(" in hle_source
assert "-DSTRONGHOLD_XSDK_TARGET=1" in asset_workflow and "-fsyntax-only xbox360/win32_hle.c" in asset_workflow, "host CI must compile the Xbox-only HLE branch against fake XSDK declarations"
scanner = Path("tools/release/scan_runtime_contract.py").read_text(encoding="utf-8")
assert "EXCLUDED_FILES" not in scanner, "all xbox360 runtime headers must remain in the precision/file-API scan"
assert '"xbox360/tools/audit_map_gm1_bindings.c"' in workflow
assert "/tmp/audit_map_gm1_bindings \\" in workflow
assert "format-inputs/spot-check.map format-inputs/gm" in workflow
assert all(name in workflow for name in (
    "tile_land8.gm1", "tile_chevrons.gm1", "tile_sea8.gm1",
    "tile_cliffs.gm1", "tile_land3.gm1", "tile_goods.gm1",
)), "GATE-B must stage all six executable-registered MAP GM1 resources"
assert "python3 tools/release/scan_console_safety.py" in workflow
assert "python3 tools/release/inspect_xex2.py" in workflow
assert "XENIA Canary — real XEX runtime profile" in workflow
present_source = Path("xbox360/xenia_headless_present.c").read_text(encoding="utf-8")
present_header = Path("xbox360/xenia_headless_present.h").read_text(encoding="utf-8")
assert "STRONGHOLD_XENIA_PRESENT_BUFFERS = 2u" in present_source
assert "buffers[2]" in present_header and "fence_pending[2]" in present_header
assert "test_xenia_headless_present_fast" in workflow, "two-buffer Xenia presenter regression must run in Fast Track"
assert 'find "$HOME" -type f -name StrongholdXeniaProfile.log' in workflow, "Xenia cache: profile guest-log fallback is not collected"
xenia_job = workflow.split("  xenia-profile:", 1)[1].split("  spot-check:", 1)[0]
assert "Host-test exact XEX identity verifier" in xenia_job
assert "python3 tools/tests/test_verify_xenia_exact_xex.py" in xenia_job
assert "Run exact GATE-A StrongholdHD.xex in Xenia" in xenia_job
assert 'find build-artifact -type f -name StrongholdHD.xex -print -quit' in xenia_job
assert "StrongholdXbox360.log" in xenia_job
assert "python3 tools/release/verify_xenia_exact_xex.py" in xenia_job
assert "--build-hash-log" in xenia_job and '--source-head "$GITHUB_SHA"' in xenia_job
exact_verifier = Path("tools/release/verify_xenia_exact_xex.py").read_text(encoding="utf-8")
assert "gate_a_hash_log_match" in exact_verifier
assert "TITLE_START" in exact_verifier
assert "gameplay_claim" in exact_verifier and "False" in exact_verifier
prerelease_job = workflow.split("  publish-pre-release:", 1)[1].split("  publish-final-release:", 1)[0]
assert "if: ${{ false }}" in prerelease_job, "intermediate GitHub Releases must remain disabled"
final_release_job = workflow.split("  publish-final-release:", 1)[1]
assert "all_gates_closed == 'true'" in final_release_job
assert "milestones_passed == 'true'" in final_release_job
assert "release_authorized == 'true'" in final_release_job
assert 'XENIA_GUEST_LOG_FOUND:' in workflow, "Xenia guest-log provenance is not reported"

# Keep diagnostic XEX/Xenia evidence available even when the public-source policy fails.
build_step = workflow.index("name: Build Stronghold XEX2")
source_policy_step = workflow.index("name: Public source-archive exclusion gate (release blocker)")
assert source_policy_step > build_step, "source privacy remains a release blocker but must not prevent diagnostic XEX2 build"
assert workflow.count("python3 tools/tests/test_public_asset_exclusion.py") == 1
assert "if: ${{ always() && needs.build.result != 'cancelled' && needs.build.result != 'skipped' }}" in workflow
release_prep_job = workflow.split("  release-prep:", 1)[1].split("  release-lock:", 1)[0]
assert "needs: [smoke, build]" in release_prep_job, "a failed source policy/build must continue to block release prep"
# Production gamepad routing must not share face buttons/Back with asset-viewer shortcuts.
production_target = cmake_source.split("add_executable(StrongholdHD", 1)[1].split("# Xenos GPU", 1)[0]
assert "STRONGHOLD_DIAGNOSTIC_INPUT" not in production_target
xenia_profile_target = cmake_source.split("add_executable(StrongholdXeniaProfile", 1)[1].split("xsdk_add_shaders", 1)[0]
assert "STRONGHOLD_DIAGNOSTIC_INPUT=1" in xenia_profile_target
assert "BACK: PAUSE REQUEST  RTS HOST: NOT ATTACHED" in main_source
assert "V6 INPUT: LS POINTER  RS CAMERA" in main_source

assert "bool draw_focus_marker" in main_source
assert "if (draw_focus_marker)" in main_source
assert "focus_cursor_x - 4, focus_cursor_y - 4" in main_source
assert "v6_gamepad.cursor_x_fp >> 16" in main_source
assert "#include \"map_world.h\"" in main_source
assert "stronghold_map_world_load(" in main_source
assert "stronghold_map_world_get_tile_by_index(" in main_source
assert "MAP_WORLD_RUNTIME=READY" in main_source
assert "s1001=%u s1002=%u s1003=%u s1004=%u s1005=%u s1006=%u s1008=%u s1036=%u s1037=%u s1045=%u" in main_source
map_world_header = Path("xbox360/map_world.h").read_text(encoding="utf-8")
map_world_source = Path("xbox360/map_world.c").read_text(encoding="utf-8")
map_world_test = Path("xbox360/tests/test_map_world.c").read_text(encoding="utf-8")
assert all(f"section_{sid}" in map_world_header for sid in (
    "1001", "1002", "1003", "1004", "1005", "1006", "1008", "1036", "1037", "1045"
))
assert "MAP_WORLD_LAYER_COUNT = 10u" in map_world_source
assert "ten source-verified MAP layers" in map_world_test
assert "STRONGHOLD_MAP_WORLD_SECTION_1036_BYTES" in map_world_header
assert "STRONGHOLD_MAP_WORLD_SECTION_1037_BYTES" in map_world_header
assert main_source.index("MAP_WORLD_RUNTIME=READY") > main_source.index("*world_storage = candidate_world_storage")
assert "{ 1003u, 4u }" not in main_source and "{ 1005u, 1u }" not in main_source
assert "height=%u logical=%u" not in main_source
assert "*world_storage = candidate_world_storage" in main_source
assert "free(runtime_map_world_storage);" in main_source
assert "STRONGHOLD_K3_MAP_ONLY" in main_source
atlas_path_source = main_source.split(
    "static bool load_baked_tile_atlas_page(", 1
)[1].split("static bool load_baked_tile_atlas(", 1)[0]
assert "char path[STRONGHOLD_BAKED_ATLAS_PATH_BYTES];" in atlas_path_source
audit_path_source = main_source.split(
    "static bool audit_runtime_gm1_registry(void)", 1
)[1].split("#endif", 1)[0]
assert "char path[STRONGHOLD_PLATFORM_PATH_BYTES];" in audit_path_source
platform_file_header = Path("xbox360/platform_file.h").read_text(encoding="utf-8")
assert "STRONGHOLD_PLATFORM_PATH_BYTES = 512" in platform_file_header
assert "#if defined(STRONGHOLD_K2_DEMO_ONLY)\ntypedef struct {" in main_source
assert "&& !defined(STRONGHOLD_K3_MAP_ONLY)\n    StrongholdMapWorld runtime_map_world" in main_source
assert (
    "#if !defined(STRONGHOLD_K2_DEMO_ONLY) && !defined(STRONGHOLD_K3_MAP_ONLY)\n"
    "    runtime_map_world = (StrongholdMapWorld){ 0 };\n"
    "#endif\n    release_renderer(&renderer);" in main_source
)
assert "char overlay[1024];" in main_source
k3_source = main_source.split("#elif defined(STRONGHOLD_K3_MAP_ONLY)", 1)[1].split(
    "#elif defined(STRONGHOLD_XENIA_PROFILE)", 1
)[0]
assert "(void)runtime_map_world;" not in k3_source
assert "load_runtime_gm1_tileset" not in k3_source
assert "audit_runtime_gm1_registry" not in k3_source
assert "const bool atlas_page_chord_down = false;" in main_source
assert (
    "#if defined(STRONGHOLD_K2_DEMO_ONLY) || defined(STRONGHOLD_K3_MAP_ONLY) || defined(STRONGHOLD_DIAGNOSTIC_INPUT)\n"
    "            /* Diagnostic viewers may exit with Back; production reserves it for the V6 pause request. */\n"
    "            if ((input.gamepad.buttons & INPUT_GAMEPAD_BACK) != 0)\n"
    "                running = false;\n"
    "#endif"
) in main_source
assert "Diagnostic viewers may exit with Back; production reserves it for the V6 pause request." in main_source
assert '"xbox360/rts_input.c"' in workflow and '"xbox360/rts_input.h"' in workflow
assert '"xbox360/rts_simulation.c"' in workflow and '"xbox360/rts_simulation.h"' in workflow
assert '"xbox360/tests/test_rts_simulation.c"' in workflow
assert "/tmp/test_rts_simulation_fast" in workflow
assert "/tmp/test_rts_simulation_analyzer_fast" in workflow
cmake_sources = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8").split("set(STRONGHOLD_SOURCES", 1)[1].split(")", 1)[0]
assert "rts_input.c" in cmake_sources and "rts_simulation.c" in cmake_sources
print("PASS: Fast Track preserves active runs and wires R101, retail-import and Xenia gates")
