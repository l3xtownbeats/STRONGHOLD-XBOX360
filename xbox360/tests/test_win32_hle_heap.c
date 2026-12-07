#include "win32_hle.h"
#include "win32_imports.h"
#include "recomp_dispatch.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void register_api(
    StrongholdWin32ImportTable *imports,
    StrongholdRecompDispatch *dispatch,
    const char *name,
    uint32_t stub_va,
    StrongholdRecompFunction function)
{
    assert(stronghold_win32_import_bind_name(
        imports, "KERNEL32.dll", name, stub_va) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(stronghold_recomp_bind(dispatch, stub_va, function) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
}

static void call_api(
    StrongholdX86CpuState *cpu,
    StrongholdGuestMemory *memory,
    const StrongholdRecompDispatch *dispatch,
    uint32_t stub_va,
    uint32_t return_va,
    uint32_t stack_va,
    const uint32_t *args,
    size_t arg_count)
{
    assert(stronghold_guest_write32(memory, stack_va, return_va));
    for (size_t i = 0u; i < arg_count; ++i) {
        assert(stronghold_guest_write32(
            memory, stack_va + 4u + (uint32_t)i * 4u, args[i]));
    }
    cpu->eip = stub_va;
    cpu->gpr[STRONGHOLD_X86_ESP] = stack_va;
    assert(stronghold_recomp_step(dispatch, cpu) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu->eip == return_va);
    assert(cpu->gpr[STRONGHOLD_X86_ESP] ==
           stack_va + 4u + (uint32_t)arg_count * 4u);
}

int main(void)
{
    uint8_t arena[0x10000] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdGuestHeap heap;
    StrongholdGuestHeapBlock heap_blocks[64];
    StrongholdWin32HleContext context;
    StrongholdWin32ImportBinding import_storage[9];
    StrongholdWin32ImportTable imports;
    StrongholdRecompEntry dispatch_storage[9];
    StrongholdRecompDispatch dispatch;
    StrongholdX86CpuState cpu;
    const uint32_t heap_handle = 0x48454150u;
    const uint32_t stack_va = 0x0040F000u;
    const uint32_t return_va = 0x00403000u;
    uint32_t args[4], value = 0u, allocation = 0u;
    uint32_t private_allocations[384] = {0u};

    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    assert(stronghold_guest_heap_init(
        &heap, &memory, 0x00401000u, 0x8000u, heap_blocks, 64u));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    assert(stronghold_win32_hle_attach_process_heap(
        &context, &heap, heap_handle));
    assert(stronghold_win32_import_table_init(&imports, import_storage, 9u));
    assert(stronghold_recomp_dispatch_init(&dispatch, dispatch_storage, 9u));

    register_api(&imports, &dispatch, "GetProcessHeap", 0x00400040u,
                 stronghold_win32_hle_get_process_heap);
    register_api(&imports, &dispatch, "HeapAlloc", 0x00400044u,
                 stronghold_win32_hle_heap_alloc);
    register_api(&imports, &dispatch, "HeapFree", 0x00400048u,
                 stronghold_win32_hle_heap_free);
    register_api(&imports, &dispatch, "HeapReAlloc", 0x0040004Cu,
                 stronghold_win32_hle_heap_realloc);
    register_api(&imports, &dispatch, "HeapSize", 0x00400050u,
                 stronghold_win32_hle_heap_size);
    register_api(&imports, &dispatch, "VirtualAlloc", 0x00400054u,
                 stronghold_win32_hle_virtual_alloc);
    register_api(&imports, &dispatch, "VirtualFree", 0x00400058u,
                 stronghold_win32_hle_virtual_free);
    register_api(&imports, &dispatch, "HeapCreate", 0x0040005Cu,
                 stronghold_win32_hle_heap_create);
    register_api(&imports, &dispatch, "HeapDestroy", 0x00400060u,
                 stronghold_win32_hle_heap_destroy);

    stronghold_x86_cpu_reset(&cpu);
    cpu.host_context = &context;
    call_api(&cpu, &memory, &dispatch, 0x00400040u, return_va, stack_va, NULL, 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == heap_handle);

    args[0] = 0u; args[1] = 0x2000u; args[2] = 0x4000u;
    call_api(&cpu, &memory, &dispatch, 0x0040005Cu, return_va, stack_va, args, 3u);
    const uint32_t private_heap = cpu.gpr[STRONGHOLD_X86_EAX];
    assert(private_heap != 0u && private_heap != heap_handle);
    assert(context.heap_diagnostics.create_failure ==
           STRONGHOLD_WIN32_HEAP_DIAG_OK);
    assert(context.heap_diagnostics.create_flags == 0u);
    assert(context.heap_diagnostics.create_initial_size == 0x2000u);
    assert(context.heap_diagnostics.create_maximum_size == 0x4000u);
    assert(context.heap_diagnostics.create_result == private_heap);

    /* A CRT startup heap uses many small allocations. Keep the guest arena
     * comfortably free while forcing the allocator metadata beyond the previous 256-entry limit. This catches false OOM caused by block-table exhaustion. */
    for (size_t i = 0u; i < 384u; ++i) {
        args[0] = private_heap;
        args[1] = 0u;
        args[2] = 16u;
        call_api(&cpu, &memory, &dispatch, 0x00400044u,
                 return_va, stack_va, args, 3u);
        private_allocations[i] = cpu.gpr[STRONGHOLD_X86_EAX];
        assert(private_allocations[i] != 0u);
        assert(context.heap_diagnostics.alloc_failure ==
               STRONGHOLD_WIN32_HEAP_DIAG_OK);
    }
    assert(context.heap_diagnostics.alloc_heap_capacity ==
           STRONGHOLD_WIN32_HLE_PRIVATE_HEAP_BLOCKS);
    assert(context.heap_diagnostics.alloc_heap_blocks > 256u);
    for (size_t i = 384u; i != 0u; --i) {
        args[0] = private_heap;
        args[1] = 0u;
        args[2] = private_allocations[i - 1u];
        call_api(&cpu, &memory, &dispatch, 0x00400048u,
                 return_va, stack_va, args, 3u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    }

    args[0] = private_heap; args[1] = 0x8u; args[2] = 64u;
    call_api(&cpu, &memory, &dispatch, 0x00400044u, return_va, stack_va, args, 3u);
    const uint32_t private_allocation = cpu.gpr[STRONGHOLD_X86_EAX];
    assert(private_allocation != 0u);
    assert(context.heap_diagnostics.alloc_failure ==
           STRONGHOLD_WIN32_HEAP_DIAG_OK);
    assert(context.heap_diagnostics.alloc_heap_handle == private_heap);
    assert(context.heap_diagnostics.alloc_flags == 0x8u);
    assert(context.heap_diagnostics.alloc_size == 64u);
    assert(context.heap_diagnostics.alloc_result == private_allocation);
    assert(stronghold_guest_read32(&memory, private_allocation, &value) && value == 0u);
    args[0] = private_heap; args[1] = 0u; args[2] = private_allocation;
    call_api(&cpu, &memory, &dispatch, 0x00400048u, return_va, stack_va, args, 3u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    args[0] = private_heap;
    call_api(&cpu, &memory, &dispatch, 0x00400060u, return_va, stack_va, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    args[0] = private_heap; args[1] = 0u; args[2] = private_allocation;
    call_api(&cpu, &memory, &dispatch, 0x00400050u, return_va, stack_va, args, 3u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_MAX);
    args[0] = heap_handle;
    call_api(&cpu, &memory, &dispatch, 0x00400060u, return_va, stack_va, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);

    args[0] = 0xDEADBEEFu; args[1] = 0u; args[2] = 32u;
    call_api(&cpu, &memory, &dispatch, 0x00400044u, return_va, stack_va, args, 3u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.heap_diagnostics.alloc_failure ==
           STRONGHOLD_WIN32_HEAP_DIAG_INVALID_HANDLE);

    args[0] = heap_handle;
    args[1] = 0x8u; /* HEAP_ZERO_MEMORY */
    args[2] = 32u;
    call_api(&cpu, &memory, &dispatch, 0x00400044u, return_va, stack_va, args, 3u);
    allocation = cpu.gpr[STRONGHOLD_X86_EAX];
    assert(allocation >= 0x00401000u);
    assert((allocation & 7u) == 0u);
    assert(stronghold_guest_read32(&memory, allocation, &value) && value == 0u);
    assert(stronghold_guest_write32(&memory, allocation, 0xAABBCCDDu));

    args[0] = heap_handle; args[1] = 0u; args[2] = allocation;
    call_api(&cpu, &memory, &dispatch, 0x00400050u, return_va, stack_va, args, 3u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 32u);

    args[0] = heap_handle; args[1] = 0x8u; args[2] = allocation; args[3] = 64u;
    call_api(&cpu, &memory, &dispatch, 0x0040004Cu, return_va, stack_va, args, 4u);
    allocation = cpu.gpr[STRONGHOLD_X86_EAX];
    assert(allocation != 0u);
    assert(stronghold_guest_read32(&memory, allocation, &value));
    assert(value == 0xAABBCCDDu);
    assert(stronghold_guest_read32(&memory, allocation + 32u, &value));
    assert(value == 0u);

    args[0] = heap_handle; args[1] = 0u; args[2] = allocation;
    call_api(&cpu, &memory, &dispatch, 0x00400050u, return_va, stack_va, args, 3u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 64u);
    call_api(&cpu, &memory, &dispatch, 0x00400048u, return_va, stack_va, args, 3u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);

    args[0] = 0u; args[1] = 0x1234u; args[2] = 0x3000u; args[3] = 0x04u;
    call_api(&cpu, &memory, &dispatch, 0x00400054u, return_va, stack_va, args, 4u);
    allocation = cpu.gpr[STRONGHOLD_X86_EAX];
    assert(allocation != 0u && (allocation & 0xFFFu) == 0u);
    assert(stronghold_guest_read32(&memory, allocation, &value) && value == 0u);
    assert(stronghold_guest_read32(&memory, allocation + 0x1FFCu, &value) &&
           value == 0u);

    args[0] = allocation; args[1] = 0u; args[2] = 0x8000u;
    call_api(&cpu, &memory, &dispatch, 0x00400058u, return_va, stack_va, args, 3u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);

    /* The import resolver and EIP dispatcher agree on the guest stub address. */
    StrongholdPe32Import imported = { 0 };
    uint32_t resolved = 0u;
    strcpy(imported.module, "kernel32.DLL");
    strcpy(imported.name, "VirtualAlloc");
    assert(stronghold_win32_import_resolve(&imports, &imported, &resolved));
    assert(resolved == 0x00400054u);

    puts("win32_hle_heap: PASS");
    return 0;
}
