#include "win32_hle_runtime.h"
#include "win32_hle.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t present_count;
static uint32_t present_width;
static uint32_t present_height;

static void present_cb(
    void *user,
    uint32_t pixels,
    uint32_t width,
    uint32_t height,
    uint32_t pitch)
{
    (void)user;
    assert(pixels != 0u);
    assert(pitch >= width * 2u);
    present_width = width;
    present_height = height;
    ++present_count;
}

static void stack_call(
    StrongholdGuestMemory *memory,
    StrongholdX86CpuState *cpu,
    uint32_t esp,
    uint32_t return_va,
    const uint32_t *args,
    size_t count,
    uint32_t target)
{
    assert(stronghold_guest_write32(memory, esp, return_va));
    for (size_t i = 0u; i < count; ++i)
        assert(stronghold_guest_write32(
            memory, esp + 4u + (uint32_t)i * 4u, args[i]));
    cpu->gpr[STRONGHOLD_X86_ESP] = esp;
    cpu->eip = target;
    assert(stronghold_recomp_step(cpu->dispatch, cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu->exception_code == 0u);
    assert(cpu->eip == return_va);
}

int main(void)
{
    enum {
        ARENA_SIZE = 0x04000000u,
        ESP = 0x03F00000u,
        OUT_DEVICE = 0x00410000u,
        OUT_DEVICE2 = 0x00410100u,
        DDS_DESC = 0x00411000u,
        OUT_SURFACE = 0x00412000u,
        LOCK_DESC = 0x00413000u
    };
    uint8_t *arena = (uint8_t *)calloc(ARENA_SIZE, 1u);
    assert(arena != NULL);

    StrongholdGuestMemory memory;
    StrongholdWin32HleRuntime runtime;
    StrongholdX86CpuState cpu;
    assert(stronghold_guest_memory_init(&memory, arena, 0u, ARENA_SIZE));
    assert(stronghold_win32_hle_runtime_init(
        &runtime, &memory,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE) ==
        STRONGHOLD_WIN32_HLE_RUNTIME_OK);
    assert(stronghold_win32_hle_runtime_attach_process_heap(&runtime));

    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_win32_hle_runtime_attach_cpu(&runtime, &cpu));
    stronghold_ddraw_hle_set_present(
        &runtime.context, present_cb, NULL);

    /* Resolve DirectDrawCreate from the native import registry. */
    StrongholdPe32Import import = {0};
    uint32_t stub = 0u;
    (void)strcpy(import.module, "DDRAW.dll");
    (void)strcpy(import.name, "DirectDrawCreate");
    assert(stronghold_win32_import_resolve(
        &runtime.imports, &import, &stub));
    cpu.gpr[STRONGHOLD_X86_ESP] = ESP;
    assert(stronghold_guest_write32(&memory, ESP, 0x00409000u));
    assert(stronghold_guest_write32(&memory, ESP + 4u, 0u));
    assert(stronghold_guest_write32(&memory, ESP + 8u, OUT_DEVICE));
    assert(stronghold_guest_write32(&memory, ESP + 12u, 0u));
    cpu.eip = stub;
    assert(stronghold_recomp_step(&runtime.dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    uint32_t device = 0u;
    assert(stronghold_guest_read32(&memory, OUT_DEVICE, &device));
    if (device == 0u) {
        (void)fprintf(stderr,
            "DDRAW_CREATE_DEBUG eax=0x%08X exception=0x%08X host=%p heap=%p dispatch=%p bound=%u count=%zu esp=0x%08X eip=0x%08X\\n",
            cpu.gpr[STRONGHOLD_X86_EAX], cpu.exception_code,
            cpu.host_context, (void *)runtime.context.process_heap,
            (void *)runtime.context.dispatch,
            runtime.context.ddraw_methods_bound ? 1u : 0u,
            runtime.dispatch.count,
            cpu.gpr[STRONGHOLD_X86_ESP], cpu.eip);
    }
    assert(device != 0u);

    uint32_t device_vtable = 0u;
    assert(stronghold_guest_read32(&memory, device, &device_vtable));
    assert(device_vtable != 0u);

    /* SetDisplayMode(1920,1080,16,60,0). */
    uint32_t method = 0u;
    assert(stronghold_guest_read32(&memory, device_vtable + 21u * 4u, &method));
    const uint32_t set_mode[] = { device, 1920u, 1080u, 16u, 60u, 0u };
    stack_call(&memory, &cpu, ESP, 0x00409004u, set_mode, 6u, method);
    if (cpu.gpr[STRONGHOLD_X86_EAX] != 0u) {
        size_t match_count = 0u;
        size_t match_index = SIZE_MAX;
        for (size_t i = 0u; i < runtime.dispatch.count; ++i) {
            if (runtime.dispatch.entries[i].guest_va == method) {
                ++match_count;
                match_index = i;
            }
        }
        (void)fprintf(stderr,
            "DDRAW_SETMODE_DEBUG method=0x%08X eax=0x%08X exception=0x%08X bound=%u dispatch_count=%zu matches=%zu index=%zu\\n",
            method, cpu.gpr[STRONGHOLD_X86_EAX], cpu.exception_code,
            runtime.context.ddraw_methods_bound ? 1u : 0u,
            runtime.dispatch.count, match_count, match_index);
    }
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);

    /* Primary+flip surface. */
    uint8_t zero_desc[124] = {0};
    assert(stronghold_guest_write_bytes(
        &memory, DDS_DESC, zero_desc, sizeof(zero_desc)));
    assert(stronghold_guest_write32(
        &memory, DDS_DESC + 4u, 0x00000007u));
    assert(stronghold_guest_write32(&memory, DDS_DESC + 8u, 64u));
    assert(stronghold_guest_write32(&memory, DDS_DESC + 12u, 64u));
    assert(stronghold_guest_write32(
        &memory, DDS_DESC + 104u, 0x00000210u));
    const uint32_t create_surface[] = {
        device, DDS_DESC, OUT_SURFACE, 0u
    };
    assert(stronghold_guest_write32(&memory, ESP, 0x00409008u));
    for (size_t i=0;i<4;i++)
        assert(stronghold_guest_write32(
            &memory, ESP+4u+(uint32_t)i*4u, create_surface[i]));
    assert(stronghold_guest_read32(
        &memory, device_vtable + 6u * 4u, &method));
    cpu.gpr[STRONGHOLD_X86_ESP]=ESP;
    cpu.eip=method;
    assert(stronghold_recomp_step(&runtime.dispatch,&cpu)==STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eip==0x00409008u);
    if (cpu.gpr[STRONGHOLD_X86_EAX] != 0u || cpu.exception_code != 0u) {
        (void)fprintf(stderr,
            "DirectDraw CreateSurface HRESULT=0x%08x exception=0x%08x ESP=0x%08x\n",
            cpu.gpr[STRONGHOLD_X86_EAX], cpu.exception_code,
            cpu.gpr[STRONGHOLD_X86_ESP]);
    }
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(cpu.exception_code == 0u);
    uint32_t surface=0u;
    assert(stronghold_guest_read32(&memory,OUT_SURFACE,&surface));
    if (surface == 0u) {
        uint32_t flags = 0u, width = 0u, height = 0u, caps = 0u;
        (void)stronghold_guest_read32(&memory, DDS_DESC + 4u, &flags);
        (void)stronghold_guest_read32(&memory, DDS_DESC + 8u, &height);
        (void)stronghold_guest_read32(&memory, DDS_DESC + 12u, &width);
        (void)stronghold_guest_read32(&memory, DDS_DESC + 104u, &caps);
        (void)fprintf(stderr,
            "DDRAW_SURFACE_DEBUG eax=0x%08X exception=0x%08X method=0x%08X flags=0x%08X width=%u height=%u caps=0x%08X heap_blocks=%zu dispatch_count=%zu\\n",
            cpu.gpr[STRONGHOLD_X86_EAX], cpu.exception_code, method,
            flags, width, height, caps,
            runtime.process_heap.block_count, runtime.dispatch.count);
    }
    assert(surface!=0u);

    uint32_t surface_vtable=0u;
    assert(stronghold_guest_read32(&memory,surface,&surface_vtable));
    assert(stronghold_guest_read32(&memory,surface_vtable+25u*4u,&method));

    uint8_t lock_desc[124]={0};
    assert(stronghold_guest_write_bytes(&memory,LOCK_DESC,lock_desc,sizeof(lock_desc)));
    const uint32_t lock_args[]={surface,0u,LOCK_DESC,0u,0u};
    stack_call(&memory,&cpu,ESP,0x0040900Cu,lock_args,5u,method);
    uint32_t pixels=0u;
    assert(stronghold_guest_read32(&memory,LOCK_DESC+36u,&pixels));
    assert(pixels!=0u);
    assert(stronghold_guest_read32(&memory,surface_vtable+32u*4u,&method));
    const uint32_t unlock_args[]={surface,0u};
    stack_call(&memory,&cpu,ESP,0x00409010u,unlock_args,2u,method);
    assert(present_count>=1u);
    assert(present_width==64u && present_height==64u);

    /* A missing host presentation callback must never be reported as a
     * successful visible frame. Exercise IDirectDrawSurface::Flip. */
    stronghold_ddraw_hle_set_present(&runtime.context, NULL, NULL);
    assert(stronghold_guest_read32(&memory, surface_vtable + 11u * 4u, &method));
    const uint32_t flip_args[] = {surface, 0u, 0u};
    stack_call(&memory, &cpu, ESP, 0x00409018u, flip_args, 3u, method);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_C(0x88760096));
    stronghold_ddraw_hle_set_present(&runtime.context, present_cb, NULL);

    /* IDirectDrawSurface::GetDDInterface returns the parent device and
     * increments its COM reference count. */
    uint32_t device_refs_before = 0u;
    assert(stronghold_guest_read32(
        &memory, device + 4u, &device_refs_before));
    assert(stronghold_guest_read32(
        &memory, surface_vtable + 36u * 4u, &method));
    const uint32_t get_device_args[] = { surface, OUT_DEVICE2 };
    stack_call(
        &memory, &cpu, ESP, 0x00409014u,
        get_device_args, 2u, method);
    uint32_t device_from_surface = 0u;
    assert(stronghold_guest_read32(
        &memory, OUT_DEVICE2, &device_from_surface));
    assert(device_from_surface == device);
    uint32_t device_refs_after = 0u;
    assert(stronghold_guest_read32(
        &memory, device + 4u, &device_refs_after));
    assert(device_refs_after == device_refs_before + 1u);

    free(arena);
    puts("ddraw_hle: PASS");
    return 0;
}
