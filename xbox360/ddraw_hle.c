#include "win32_hle.h"

#include "guest_heap.h"
#include "recomp_call.h"
#include "recomp_dispatch.h"

#include <stdint.h>
#include <string.h>

enum {
    DD_OK = 0u,
    DDERR_UNSUPPORTED = 0x88760096u,
    DDERR_INVALIDPARAMS = 0x88760064u,
    DDERR_OUTOFMEMORY = 0x8876000Eu,
    DDSCAPS_PRIMARYSURFACE = 0x00000200u,
    DDSCAPS_BACKBUFFER = 0x00000004u,
    DDSCAPS_FLIP = 0x00000010u,
    DDSD_CAPS = 0x00000001u,
    DDSD_HEIGHT = 0x00000002u,
    DDSD_WIDTH = 0x00000004u,
    DDSD_PITCH = 0x00000008u,
    DDSD_PIXELFORMAT = 0x00001000u,
    DDPIXELFORMAT_RGBT = 0x00000040u,
    DDERR_WASSTILLDRAWING = 0x8876021Cu,
    DD_DEVICE_BYTES = 24,
    DD_SURFACE_BYTES = 60,
    DD_DEVICE_VTABLE_SLOTS = 31,
    DD_SURFACE_VTABLE_SLOTS = 40,
    DD_DEVICE_VTABLE_BASE = 0xE3000000u,
    DD_SURFACE_VTABLE_BASE = 0xE3001000u
};

static uint32_t read_u32(
    StrongholdWin32HleContext *context, uint32_t va)
{
    uint32_t value = 0u;
    if (context == NULL || context->memory == NULL ||
        !stronghold_guest_read32(context->memory, va, &value))
        return 0u;
    return value;
}

static bool write_u32(
    StrongholdWin32HleContext *context, uint32_t va, uint32_t value)
{
    return context != NULL && context->memory != NULL &&
           stronghold_guest_write32(context->memory, va, value);
}

static bool read_arg(
    StrongholdX86CpuState *cpu,
    uint32_t index,
    uint32_t *value)
{
    if (cpu == NULL || cpu->memory == NULL || value == NULL)
        return false;
    return stronghold_guest_read32(
        cpu->memory,
        cpu->gpr[STRONGHOLD_X86_ESP] + 4u + index * 4u,
        value);
}

static bool dd_finish(
    StrongholdX86CpuState *cpu,
    StrongholdWin32HleContext *context,
    uint16_t bytes)
{
    if (stronghold_x86_ret32(cpu, context->memory, bytes))
        return true;
    cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
    return false;
}

static uint32_t dd_this(StrongholdX86CpuState *cpu)
{
    uint32_t value = 0u;
    (void)read_arg(cpu, 0u, &value);
    return value;
}

static uint32_t dd_surface_pixels(
    StrongholdWin32HleContext *context, uint32_t surface)
{
    return read_u32(context, surface + 20u);
}

static uint32_t dd_surface_width(
    StrongholdWin32HleContext *context, uint32_t surface)
{
    return read_u32(context, surface + 8u);
}

static uint32_t dd_surface_height(
    StrongholdWin32HleContext *context, uint32_t surface)
{
    return read_u32(context, surface + 12u);
}

static uint32_t dd_surface_pitch(
    StrongholdWin32HleContext *context, uint32_t surface)
{
    return read_u32(context, surface + 16u);
}

static uint32_t dd_surface_caps(
    StrongholdWin32HleContext *context, uint32_t surface)
{
    return read_u32(context, surface + 24u);
}

static bool dd_set_pixels(
    StrongholdWin32HleContext *context,
    uint32_t surface,
    uint32_t pixels)
{
    return write_u32(context, surface + 20u, pixels);
}

static bool dd_surface_present(
    StrongholdWin32HleContext *context, uint32_t surface)
{
    if (context == NULL || context->ddraw_present == NULL)
        return false;
    const uint32_t pixels = dd_surface_pixels(context, surface);
    const uint32_t width = dd_surface_width(context, surface);
    const uint32_t height = dd_surface_height(context, surface);
    const uint32_t pitch = dd_surface_pitch(context, surface);
    if (pixels == 0u || width == 0u || height == 0u || pitch == 0u)
        return false;
    context->ddraw_present(
        context->ddraw_present_user, pixels, width, height, pitch);
    return true;
}

static bool dd_bind(
    StrongholdWin32HleContext *context,
    uint32_t guest_va,
    StrongholdRecompFunction function)
{
    if (context == NULL || context->dispatch == NULL ||
        guest_va == 0u || function == NULL)
        return false;

    /* build_vtable first installs argc-correct fallback callbacks for every
     * COM slot, then replaces selected slots with their concrete methods.
     * Keep the generic dispatcher globally duplicate-safe; replacement is
     * deliberately local to this DirectDraw vtable builder. */
    for (size_t i = 0u; i < context->dispatch->count; ++i) {
        StrongholdRecompEntry *const entry =
            &context->dispatch->entries[i];
        if (entry->guest_va == guest_va) {
            entry->function = function;
            return true;
        }
    }

    return stronghold_recomp_bind(
        context->dispatch, guest_va, function) ==
        STRONGHOLD_RECOMP_DISPATCH_OK;
}

static void ddraw_stub1(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    if (cpu == NULL || context == NULL || !dd_finish(cpu, context, 4u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_UNSUPPORTED;
}

static void ddraw_stub2(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    if (cpu == NULL || context == NULL || !dd_finish(cpu, context, 8u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_UNSUPPORTED;
}

static void ddraw_stub3(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    if (cpu == NULL || context == NULL || !dd_finish(cpu, context, 12u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_UNSUPPORTED;
}

static void ddraw_stub4(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    if (cpu == NULL || context == NULL || !dd_finish(cpu, context, 16u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_UNSUPPORTED;
}

static void ddraw_stub5(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    if (cpu == NULL || context == NULL || !dd_finish(cpu, context, 20u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_UNSUPPORTED;
}

static void ddraw_stub6(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    if (cpu == NULL || context == NULL || !dd_finish(cpu, context, 24u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_UNSUPPORTED;
}

static bool ddraw_alloc_guest(
    StrongholdWin32HleContext *context,
    uint32_t bytes,
    uint32_t alignment,
    uint32_t *guest_va)
{
    return context != NULL && context->process_heap != NULL &&
           stronghold_guest_heap_alloc(
               context->process_heap, bytes, alignment, guest_va);
}

static bool ddraw_write_desc(
    StrongholdWin32HleContext *context,
    uint32_t surface,
    uint32_t desc)
{
    if (context == NULL || desc == 0u)
        return false;
    uint8_t zero[124] = {0};
    if (!stronghold_guest_write_bytes(context->memory, desc, zero, sizeof(zero)))
        return false;
    const uint32_t width = dd_surface_width(context, surface);
    const uint32_t height = dd_surface_height(context, surface);
    const uint32_t pitch = dd_surface_pitch(context, surface);
    const uint32_t pixels = dd_surface_pixels(context, surface);
    const uint32_t caps = dd_surface_caps(context, surface);
    if (!write_u32(context, desc, 124u) ||
        !write_u32(context, desc + 4u,
                   DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH |
                   DDSD_PITCH | DDSD_PIXELFORMAT) ||
        !write_u32(context, desc + 8u, height) ||
        !write_u32(context, desc + 12u, width) ||
        !write_u32(context, desc + 16u, pitch) ||
        !write_u32(context, desc + 36u, pixels) ||
        !write_u32(context, desc + 104u, caps) ||
        !write_u32(context, desc + 72u, 32u) ||
        !write_u32(context, desc + 76u, DDPIXELFORMAT_RGBT) ||
        !write_u32(context, desc + 84u, 16u) ||
        !write_u32(context, desc + 88u, 0xF800u) ||
        !write_u32(context, desc + 92u, 0x07E0u) ||
        !write_u32(context, desc + 96u, 0x001Fu))
        return false;
    return true;
}

static void ddraw_device_query_interface(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), out = 0u;
    (void)read_arg(cpu, 2u, &out);
    if (context == NULL || !dd_finish(cpu, context, 12u) ||
        out == 0u)
        return;
    (void)write_u32(context, out, self);
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_device_add_ref(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu);
    if (context == NULL || !dd_finish(cpu, context, 4u))
        return;
    const uint32_t ref = read_u32(context, self + 4u) + 1u;
    (void)write_u32(context, self + 4u, ref);
    cpu->gpr[STRONGHOLD_X86_EAX] = ref;
}

static void ddraw_device_release(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu);
    if (context == NULL || !dd_finish(cpu, context, 4u))
        return;
    uint32_t ref = read_u32(context, self + 4u);
    if (ref > 1u) {
        --ref;
        (void)write_u32(context, self + 4u, ref);
    } else if (self != 0u && context->process_heap != NULL) {
        (void)stronghold_guest_heap_free(context->process_heap, self);
        ref = 0u;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = ref;
}

static void ddraw_device_create_surface(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), desc = 0u, out = 0u;
    if (!read_arg(cpu, 1u, &desc) || !read_arg(cpu, 2u, &out) ||
        context == NULL || desc == 0u || out == 0u ||
        !dd_finish(cpu, context, 16u))
        return;

    const uint32_t flags = read_u32(context, desc + 4u);
    const uint32_t device_w = read_u32(context, self + 8u);
    const uint32_t device_h = read_u32(context, self + 12u);
    uint32_t width = (flags & DDSD_WIDTH) ? read_u32(context, desc + 12u) : device_w;
    uint32_t height = (flags & DDSD_HEIGHT) ? read_u32(context, desc + 8u) : device_h;
    uint32_t caps = (flags & DDSD_CAPS) ? read_u32(context, desc + 104u) : 0u;
    if (width == 0u) width = 1280u;
    if (height == 0u) height = 720u;
    const uint32_t pitch = width * 2u;
    if (width > 8192u || height > 8192u || pitch == 0u ||
        height > UINT32_MAX / pitch) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }

    uint32_t surface = 0u, pixels = 0u;
    if (!ddraw_alloc_guest(context, DD_SURFACE_BYTES, 4u, &surface) ||
        !ddraw_alloc_guest(context, pitch * height, 64u, &pixels) ||
        !write_u32(context, surface + 0u, context->ddraw_surface_vtable_guest_va) ||
        !write_u32(context, surface + 4u, 1u) ||
        !write_u32(context, surface + 8u, width) ||
        !write_u32(context, surface + 12u, height) ||
        !write_u32(context, surface + 16u, pitch) ||
        !write_u32(context, surface + 20u, pixels) ||
        !write_u32(context, surface + 24u, caps) ||
        !write_u32(context, surface + 28u, 0u) ||
        !write_u32(context, surface + 32u, 0u) ||
        !write_u32(context, surface + 36u, 0u) ||
        !write_u32(context, surface + 40u, (caps & DDSCAPS_PRIMARYSURFACE) != 0u) ||
        !write_u32(context, surface + 44u, 0u) ||
        !write_u32(context, surface + 48u, self)) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_OUTOFMEMORY;
        if (surface != 0u) (void)stronghold_guest_heap_free(context->process_heap, surface);
        if (pixels != 0u) (void)stronghold_guest_heap_free(context->process_heap, pixels);
        return;
    }

    uint8_t zero[256] = {0};
    const uint32_t clear_chunk = sizeof(zero);
    uint32_t remain = pitch * height;
    uint32_t at = pixels;
    while (remain != 0u) {
        const uint32_t chunk = remain < clear_chunk ? remain : clear_chunk;
        if (!stronghold_guest_write_bytes(context->memory, at, zero, chunk))
            break;
        at += chunk;
        remain -= chunk;
    }

    if ((caps & DDSCAPS_PRIMARYSURFACE) != 0u &&
        (caps & DDSCAPS_FLIP) != 0u) {
        uint32_t back = 0u;
        const uint32_t back_caps = DDSCAPS_BACKBUFFER;
        if (!ddraw_alloc_guest(context, DD_SURFACE_BYTES, 4u, &back) ||
            !ddraw_alloc_guest(context, pitch * height, 64u, &pixels) ||
            !write_u32(context, back + 0u, context->ddraw_surface_vtable_guest_va) ||
            !write_u32(context, back + 4u, 1u) ||
            !write_u32(context, back + 8u, width) ||
            !write_u32(context, back + 12u, height) ||
            !write_u32(context, back + 16u, pitch) ||
            !write_u32(context, back + 20u, pixels) ||
            !write_u32(context, back + 24u, back_caps) ||
            !write_u32(context, back + 28u, 0u) ||
            !write_u32(context, back + 32u, 0u) ||
            !write_u32(context, back + 36u, 0u) ||
            !write_u32(context, back + 40u, 0u) ||
            !write_u32(context, back + 44u, 0u) ||
            !write_u32(context, back + 48u, self)) {
            cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_OUTOFMEMORY;
            return;
        }
        (void)write_u32(context, surface + 28u, back);
    }

    (void)write_u32(context, out, surface);
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_device_get_display_mode(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), desc = 0u;
    (void)read_arg(cpu, 1u, &desc);
    if (context == NULL || desc == 0u || !dd_finish(cpu, context, 8u))
        return;
    uint8_t zero[124] = {0};
    if (!stronghold_guest_write_bytes(context->memory, desc, zero, sizeof(zero))) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    const uint32_t w = read_u32(context, self + 8u);
    const uint32_t h = read_u32(context, self + 12u);
    (void)write_u32(context, desc, 124u);
    (void)write_u32(context, desc + 4u, DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT);
    (void)write_u32(context, desc + 8u, h);
    (void)write_u32(context, desc + 12u, w);
    (void)write_u32(context, desc + 16u, w * 2u);
    (void)write_u32(context, desc + 72u, 32u);
    (void)write_u32(context, desc + 76u, DDPIXELFORMAT_RGBT);
    (void)write_u32(context, desc + 84u, 16u);
    (void)write_u32(context, desc + 88u, 0xF800u);
    (void)write_u32(context, desc + 92u, 0x07E0u);
    (void)write_u32(context, desc + 96u, 0x001Fu);
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_device_set_display_mode(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), w = 0u, h = 0u, bpp = 0u;
    (void)read_arg(cpu, 1u, &w);
    (void)read_arg(cpu, 2u, &h);
    (void)read_arg(cpu, 3u, &bpp);
    if (context == NULL || !dd_finish(cpu, context, 24u))
        return;
    if (w < 320u || h < 200u || w > 8192u || h > 8192u || bpp != 16u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    (void)write_u32(context, self + 8u, w);
    (void)write_u32(context, self + 12u, h);
    (void)write_u32(context, self + 16u, bpp);
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_device_set_cooperative_level(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    if (context == NULL || !dd_finish(cpu, context, 12u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_device_wait_vblank(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    if (context == NULL || !dd_finish(cpu, context, 12u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_device_get_caps(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), hw = 0u, hel = 0u;
    (void)read_arg(cpu, 1u, &hw);
    (void)read_arg(cpu, 2u, &hel);
    if (context == NULL || !dd_finish(cpu, context, 12u))
        return;
    uint8_t zero[124] = {0};
    if (hw != 0u) (void)stronghold_guest_write_bytes(context->memory, hw, zero, sizeof(zero));
    if (hel != 0u) (void)stronghold_guest_write_bytes(context->memory, hel, zero, sizeof(zero));
    (void)write_u32(context, hw, 0x00000001u);
    (void)write_u32(context, hel, 0x00000001u);
    (void)self;
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_device_get_available_vid_mem(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t out_total = 0u, out_free = 0u;
    (void)read_arg(cpu, 2u, &out_total);
    (void)read_arg(cpu, 3u, &out_free);
    if (context == NULL || !dd_finish(cpu, context, 16u))
        return;
    if (out_total) (void)write_u32(context, out_total, 64u * 1024u * 1024u);
    if (out_free) (void)write_u32(context, out_free, 48u * 1024u * 1024u);
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_device_get_surface_from_dc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t dc = 0u, out = 0u;
    (void)read_arg(cpu, 1u, &dc);
    (void)read_arg(cpu, 2u, &out);
    if (context == NULL || !dd_finish(cpu, context, 12u))
        return;
    if (out != 0u) (void)write_u32(context, out, dc);
    cpu->gpr[STRONGHOLD_X86_EAX] = dc != 0u ? DD_OK : DDERR_INVALIDPARAMS;
}

static void ddraw_ok1(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    if (context == NULL || !dd_finish(cpu, context, 4u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_ok2(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    if (context == NULL || !dd_finish(cpu, context, 8u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_surface_get_dd_interface(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    const uint32_t self = dd_this(cpu);
    uint32_t out = 0u;
    (void)read_arg(cpu, 1u, &out);
    if (context == NULL || !dd_finish(cpu, context, 8u))
        return;

    const uint32_t device = read_u32(context, self + 48u);
    if (device == 0u || out == 0u ||
        !write_u32(context, out, device)) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    (void)write_u32(context, device + 4u,
                    read_u32(context, device + 4u) + 1u);
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_surface_query_interface(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), out = 0u;
    (void)read_arg(cpu, 2u, &out);
    if (context == NULL || !dd_finish(cpu, context, 12u))
        return;
    if (out) {
        (void)write_u32(context, out, self);
        (void)write_u32(context, self + 4u, read_u32(context, self + 4u) + 1u);
        cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
    } else {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
    }
}

static void ddraw_surface_add_ref(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu);
    if (context == NULL || !dd_finish(cpu, context, 4u))
        return;
    const uint32_t ref = read_u32(context, self + 4u) + 1u;
    (void)write_u32(context, self + 4u, ref);
    cpu->gpr[STRONGHOLD_X86_EAX] = ref;
}

static void ddraw_surface_release(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu);
    if (context == NULL || !dd_finish(cpu, context, 4u))
        return;
    uint32_t ref = read_u32(context, self + 4u);
    if (ref > 1u) {
        --ref;
        (void)write_u32(context, self + 4u, ref);
        cpu->gpr[STRONGHOLD_X86_EAX] = ref;
        return;
    }
    const uint32_t pixels = dd_surface_pixels(context, self);
    const uint32_t back = read_u32(context, self + 28u);
    if (back != 0u)
        (void)stronghold_guest_heap_free(context->process_heap, back);
    if (pixels != 0u)
        (void)stronghold_guest_heap_free(context->process_heap, pixels);
    (void)stronghold_guest_heap_free(context->process_heap, self);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

static void ddraw_surface_blt(
    StrongholdX86CpuState *cpu, bool fast)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), src = 0u, dst_rect = 0u,
             src_rect = 0u, flags = 0u;
    (void)read_arg(cpu, 1u, &dst_rect);
    if (fast) {
        (void)read_arg(cpu, 3u, &src);
        (void)read_arg(cpu, 4u, &src_rect);
        (void)read_arg(cpu, 5u, &flags);
    } else {
        (void)read_arg(cpu, 2u, &src);
        (void)read_arg(cpu, 3u, &src_rect);
        (void)read_arg(cpu, 4u, &flags);
    }
    if (context == NULL || !dd_finish(cpu, context, fast ? 20u : 24u))
        return;
    if (src == 0u || dst_rect == 0u || src_rect == 0u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    int32_t dl = (int32_t)read_u32(context, dst_rect + 0u);
    int32_t dt = (int32_t)read_u32(context, dst_rect + 4u);
    int32_t dr = (int32_t)read_u32(context, dst_rect + 8u);
    int32_t db = (int32_t)read_u32(context, dst_rect + 12u);
    int32_t sl = (int32_t)read_u32(context, src_rect + 0u);
    int32_t st = (int32_t)read_u32(context, src_rect + 4u);
    int32_t sr = (int32_t)read_u32(context, src_rect + 8u);
    int32_t sb = (int32_t)read_u32(context, src_rect + 12u);
    uint32_t dst_pixels = dd_surface_pixels(context, self);
    uint32_t src_pixels = dd_surface_pixels(context, src);
    uint32_t dst_pitch = dd_surface_pitch(context, self);
    uint32_t src_pitch = dd_surface_pitch(context, src);
    uint32_t dst_w = dd_surface_width(context, self);
    uint32_t src_w = dd_surface_width(context, src);
    if (!dst_pixels || !src_pixels || !dst_pitch || !src_pitch ||
        dr <= dl || db <= dt || sr <= sl || sb <= st ||
        (uint32_t)dr > dst_w || (uint32_t)db > dd_surface_height(context, self) ||
        (uint32_t)sr > src_w || (uint32_t)sb > dd_surface_height(context, src)) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    const uint32_t copy_w = (uint32_t)(dr - dl) < (uint32_t)(sr - sl)
        ? (uint32_t)(dr - dl) : (uint32_t)(sr - sl);
    const uint32_t copy_h = (uint32_t)(db - dt) < (uint32_t)(sb - st)
        ? (uint32_t)(db - dt) : (uint32_t)(sb - st);
    uint8_t row[16384];
    if (copy_w * 2u > sizeof(row)) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    for (uint32_t y = 0u; y < copy_h; ++y) {
        const uint32_t src_va = src_pixels +
            (uint32_t)(st + (int32_t)y) * src_pitch +
            (uint32_t)sl * 2u;
        const uint32_t dst_va = dst_pixels +
            (uint32_t)(dt + (int32_t)y) * dst_pitch +
            (uint32_t)dl * 2u;
        if (!stronghold_guest_read_bytes(
                context->memory, src_va, row, copy_w * 2u) ||
            !stronghold_guest_write_bytes(
                context->memory, dst_va, row, copy_w * 2u)) {
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
            return;
        }
    }
    (void)flags;
    const bool primary =
        (dd_surface_caps(context, self) & DDSCAPS_PRIMARYSURFACE) != 0u;
    cpu->gpr[STRONGHOLD_X86_EAX] =
        (!primary || dd_surface_present(context, self))
            ? DD_OK : DDERR_UNSUPPORTED;
}

static void ddraw_surface_blt_method(StrongholdX86CpuState *cpu)
{
    ddraw_surface_blt(cpu, false);
}

static void ddraw_surface_blt_fast_method(StrongholdX86CpuState *cpu)
{
    ddraw_surface_blt(cpu, true);
}

static void ddraw_surface_flip(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), target = 0u;
    (void)read_arg(cpu, 1u, &target);
    if (context == NULL || !dd_finish(cpu, context, 12u))
        return;
    const uint32_t back = read_u32(context, self + 28u);
    const uint32_t other = target != 0u ? target : back;
    if (other == 0u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    const uint32_t p1 = dd_surface_pixels(context, self);
    const uint32_t p2 = dd_surface_pixels(context, other);
    (void)dd_set_pixels(context, self, p2);
    (void)dd_set_pixels(context, other, p1);
    cpu->gpr[STRONGHOLD_X86_EAX] =
        dd_surface_present(context, self) ? DD_OK : DDERR_UNSUPPORTED;
}

static void ddraw_surface_get_attached_surface(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), out = 0u;
    (void)read_arg(cpu, 2u, &out);
    if (context == NULL || !dd_finish(cpu, context, 12u))
        return;
    const uint32_t back = read_u32(context, self + 28u);
    if (!out || !back) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    (void)write_u32(context, out, back);
    (void)write_u32(context, back + 4u, read_u32(context, back + 4u) + 1u);
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_surface_get_caps(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), out = 0u;
    (void)read_arg(cpu, 1u, &out);
    if (context == NULL || !dd_finish(cpu, context, 8u))
        return;
    if (out != 0u) (void)write_u32(context, out, read_u32(context, self + 24u));
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_surface_get_pixel_format(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t out = 0u;
    (void)read_arg(cpu, 1u, &out);
    if (context == NULL || !dd_finish(cpu, context, 8u))
        return;
    if (!out || !write_u32(context, out + 0u, 32u) ||
        !write_u32(context, out + 4u, DDPIXELFORMAT_RGBT) ||
        !write_u32(context, out + 8u, 0u) ||
        !write_u32(context, out + 12u, 16u) ||
        !write_u32(context, out + 16u, 0xF800u) ||
        !write_u32(context, out + 20u, 0x07E0u) ||
        !write_u32(context, out + 24u, 0x001Fu)) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_surface_get_surface_desc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), desc = 0u;
    (void)read_arg(cpu, 1u, &desc);
    if (context == NULL || !dd_finish(cpu, context, 8u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] =
        ddraw_write_desc(context, self, desc) ? DD_OK : DDERR_INVALIDPARAMS;
}

static void ddraw_surface_lock(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), rect = 0u, desc = 0u;
    (void)read_arg(cpu, 1u, &rect);
    (void)read_arg(cpu, 2u, &desc);
    if (context == NULL || !dd_finish(cpu, context, 20u))
        return;
    if (!desc) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    const uint32_t pixels = dd_surface_pixels(context, self);
    if (!pixels || !ddraw_write_desc(context, self, desc)) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    if (rect != 0u) {
        const int32_t left = (int32_t)read_u32(context, rect + 0u);
        const int32_t top = (int32_t)read_u32(context, rect + 4u);
        const int32_t right = (int32_t)read_u32(context, rect + 8u);
        const int32_t bottom = (int32_t)read_u32(context, rect + 12u);
        if (left < 0 || top < 0 || right <= left || bottom <= top ||
            (uint32_t)right > dd_surface_width(context, self) ||
            (uint32_t)bottom > dd_surface_height(context, self)) {
            cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
            return;
        }
        (void)write_u32(
            context, desc + 36u,
            pixels + (uint32_t)top * dd_surface_pitch(context, self) +
            (uint32_t)left * 2u);
    }
    (void)write_u32(context, self + 32u, read_u32(context, self + 32u) + 1u);
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_surface_unlock(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu);
    if (context == NULL || !dd_finish(cpu, context, 8u))
        return;
    uint32_t locks = read_u32(context, self + 32u);
    if (locks == 0u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    --locks;
    (void)write_u32(context, self + 32u, locks);
    if (locks == 0u &&
        (dd_surface_caps(context, self) & DDSCAPS_PRIMARYSURFACE) != 0u &&
        !dd_surface_present(context, self)) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_UNSUPPORTED;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_surface_get_dc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), out = 0u;
    (void)read_arg(cpu, 1u, &out);
    if (context == NULL || !dd_finish(cpu, context, 8u))
        return;
    if (!out || !write_u32(context, out, self)) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    (void)write_u32(context, self + 36u, read_u32(context, self + 36u) + 1u);
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_surface_release_dc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu);
    if (context == NULL || !dd_finish(cpu, context, 8u))
        return;
    uint32_t dcs = read_u32(context, self + 36u);
    if (dcs != 0u) --dcs;
    (void)write_u32(context, self + 36u, dcs);
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_surface_restore(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    if (context == NULL || !dd_finish(cpu, context, 4u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_surface_is_lost(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    if (context == NULL || !dd_finish(cpu, context, 4u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static void ddraw_surface_set_surface_desc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t self = dd_this(cpu), desc = 0u;
    (void)read_arg(cpu, 1u, &desc);
    if (context == NULL || !dd_finish(cpu, context, 8u))
        return;
    if (!desc) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    const uint32_t flags = read_u32(context, desc + 4u);
    if (flags & 0x800u) {
        const uint32_t pixels = read_u32(context, desc + 36u);
        const uint32_t pitch = read_u32(context, desc + 16u);
        if (pixels != 0u && pitch != 0u) {
            (void)write_u32(context, self + 20u, pixels);
            (void)write_u32(context, self + 16u, pitch);
        }
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

static bool build_vtable(
    StrongholdWin32HleContext *context)
{
    if (context == NULL || context->dispatch == NULL ||
        context->process_heap == NULL)
        return false;
    if (context->ddraw_methods_bound)
        return true;

    static const uint8_t device_argc[DD_DEVICE_VTABLE_SLOTS] = {
        3,1,1,1,3,5,4,3,6,6,1,3,2,2,2,2,2,2,2,1,3,6,3,4,1,3,1,1,3,4,3
    };
    static const uint8_t surface_argc[DD_SURFACE_VTABLE_SLOTS] = {
        3,1,1,2,2,6,3,6,2,3,3,3,3,2,2,2,2,2,2,3,
        2,2,2,3,1,5,2,1,2,3,3,2,2,4,2,3,2,2,2,2
    };

    for (uint32_t i = 0u; i < DD_DEVICE_VTABLE_SLOTS; ++i) {
        StrongholdRecompFunction fn =
            device_argc[i] == 1u ? ddraw_stub1 :
            device_argc[i] == 2u ? ddraw_stub2 :
            device_argc[i] == 3u ? ddraw_stub3 :
            device_argc[i] == 4u ? ddraw_stub4 :
            device_argc[i] == 5u ? ddraw_stub5 : ddraw_stub6;
        if (!dd_bind(context, DD_DEVICE_VTABLE_BASE + i * 4u, fn))
            return false;
    }
    if (!dd_bind(context, DD_DEVICE_VTABLE_BASE + 0u * 4u * 4u, ddraw_device_query_interface) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 1u * 4u * 4u, ddraw_device_add_ref) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 2u * 4u * 4u, ddraw_device_release) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 3u * 4u * 4u, ddraw_ok1) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 6u * 4u * 4u, ddraw_device_create_surface) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 11u * 4u * 4u, ddraw_device_get_caps) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 12u * 4u * 4u, ddraw_device_get_display_mode) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 18u * 4u * 4u, ddraw_ok2) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 19u * 4u * 4u, ddraw_ok1) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 20u * 4u * 4u, ddraw_device_set_cooperative_level) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 21u * 4u * 4u, ddraw_device_set_display_mode) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 22u * 4u * 4u, ddraw_device_wait_vblank) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 23u * 4u * 4u, ddraw_device_get_available_vid_mem) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 25u * 4u * 4u, ddraw_device_get_surface_from_dc) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 26u * 4u * 4u, ddraw_ok1) ||
        !dd_bind(context, DD_DEVICE_VTABLE_BASE + 27u * 4u * 4u, ddraw_ok1))
        return false;

    for (uint32_t i = 0u; i < DD_SURFACE_VTABLE_SLOTS; ++i) {
        StrongholdRecompFunction fn =
            surface_argc[i] == 1u ? ddraw_stub1 :
            surface_argc[i] == 2u ? ddraw_stub2 :
            surface_argc[i] == 3u ? ddraw_stub3 :
            surface_argc[i] == 4u ? ddraw_stub4 :
            surface_argc[i] == 5u ? ddraw_stub5 : ddraw_stub6;
        if (!dd_bind(context, DD_SURFACE_VTABLE_BASE + i * 4u, fn))
            return false;
    }
    if (!dd_bind(context, DD_SURFACE_VTABLE_BASE + 0u * 4u * 4u, ddraw_surface_query_interface) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 1u * 4u * 4u, ddraw_surface_add_ref) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 2u * 4u * 4u, ddraw_surface_release) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 5u * 4u * 4u, ddraw_surface_blt_method) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 7u * 4u * 4u, ddraw_surface_blt_fast_method) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 11u * 4u * 4u, ddraw_surface_flip) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 12u * 4u * 4u, ddraw_surface_get_attached_surface) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 13u * 4u * 4u, ddraw_ok2) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 14u * 4u * 4u, ddraw_surface_get_caps) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 17u * 4u * 4u, ddraw_surface_get_dc) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 18u * 4u * 4u, ddraw_ok2) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 21u * 4u * 4u, ddraw_surface_get_pixel_format) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 22u * 4u * 4u, ddraw_surface_get_surface_desc) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 24u * 4u * 4u, ddraw_surface_is_lost) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 25u * 4u * 4u, ddraw_surface_lock) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 26u * 4u * 4u, ddraw_surface_release_dc) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 27u * 4u * 4u, ddraw_surface_restore) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 32u * 4u * 4u, ddraw_surface_unlock) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 36u * 4u * 4u, ddraw_surface_get_dd_interface) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 37u * 4u * 4u, ddraw_ok2) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 38u * 4u * 4u, ddraw_ok2) ||
        !dd_bind(context, DD_SURFACE_VTABLE_BASE + 39u * 4u * 4u, ddraw_surface_set_surface_desc))
        return false;

    uint32_t device_table = 0u;
    uint32_t surface_table = 0u;
    if (!stronghold_guest_heap_alloc(
            context->process_heap, DD_DEVICE_VTABLE_SLOTS * 4u, 4u, &device_table) ||
        !stronghold_guest_heap_alloc(
            context->process_heap, DD_SURFACE_VTABLE_SLOTS * 4u, 4u, &surface_table))
        return false;

    for (uint32_t i = 0u; i < DD_DEVICE_VTABLE_SLOTS; ++i)
        if (!write_u32(context, device_table + i * 4u,
                       DD_DEVICE_VTABLE_BASE + i * 4u))
            return false;
    for (uint32_t i = 0u; i < DD_SURFACE_VTABLE_SLOTS; ++i)
        if (!write_u32(context, surface_table + i * 4u,
                       DD_SURFACE_VTABLE_BASE + i * 4u))
            return false;

    context->ddraw_device_vtable_guest_va = device_table;
    context->ddraw_surface_vtable_guest_va = surface_table;
    context->ddraw_methods_bound = true;
    return true;
}


void stronghold_ddraw_hle_set_present(
    StrongholdWin32HleContext *context,
    void (*present)(void *user, uint32_t pixels,
                    uint32_t width, uint32_t height,
                    uint32_t pitch),
    void *user)
{
    if (context == NULL)
        return;
    context->ddraw_present = present;
    context->ddraw_present_user = user;
}

void stronghold_ddraw_hle_direct_draw_create(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *context =
        cpu != NULL ? (StrongholdWin32HleContext *)cpu->host_context : NULL;
    uint32_t out = 0u;
    (void)read_arg(cpu, 1u, &out);
    if (context == NULL || !dd_finish(cpu, context, 12u))
        return;
    if (!build_vtable(context)) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_OUTOFMEMORY;
        return;
    }

    uint32_t device = 0u;
    if (!ddraw_alloc_guest(context, DD_DEVICE_BYTES, 4u, &device)) {
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_OUTOFMEMORY;
        return;
    }
    if (!write_u32(context, device + 0u,
                   context->ddraw_device_vtable_guest_va) ||
        !write_u32(context, device + 4u, 1u) ||
        !write_u32(context, device + 8u, 1280u) ||
        !write_u32(context, device + 12u, 720u) ||
        !write_u32(context, device + 16u, 16u) ||
        !write_u32(context, device + 20u, 0u)) {
        (void)stronghold_guest_heap_free(context->process_heap, device);
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_OUTOFMEMORY;
        return;
    }
    if (out == 0u || !write_u32(context, out, device)) {
        (void)stronghold_guest_heap_free(context->process_heap, device);
        cpu->gpr[STRONGHOLD_X86_EAX] = DDERR_INVALIDPARAMS;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = DD_OK;
}

/* Bind the specialized surface methods after the vtables exist. */
