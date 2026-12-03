        xsdk_log_write("probe: xsdk_gpu_open failed: 0x%08X", (unsigned)status);
        return 1;
    }

    status = xsdk_text_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_text_open failed: 0x%08X", (unsigned)status);
        (void)xsdk_gpu_close();
        return 1;
    }

    const StrongholdAssetProbe assets = stronghold_asset_probe();
    StrongholdImage image = { 0 };
    StrongholdImage map_preview_image = { 0 };
    StrongholdImage tile_demo_image = { 0 };
    TgxRenderer renderer = { 0 };

    load_startup_image(&image);
    (void)load_first_map_preview(&map_preview_image);
    (void)load_tile_demo_canvas(&tile_demo_image);
    if ((image.loaded || map_preview_image.loaded || tile_demo_image.loaded) &&
        !init_tgx_renderer(&renderer)) {
        release_renderer(&renderer);
        release_image(&image);
        release_image(&map_preview_image);
        release_image(&tile_demo_image);
    }

    uint32_t width = 0;
    uint32_t height = 0;
    status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_present_open failed: 0x%08X", (unsigned)status);
        release_renderer(&renderer);
        release_image(&image);
        release_image(&map_preview_image);
        release_image(&tile_demo_image);
        xsdk_text_close();
        (void)xsdk_gpu_close();
        return 1;
    }

    bool show_map_preview = !image.loaded && map_preview_image.loaded;
    bool show_tile_demo =
        !image.loaded && !map_preview_image.loaded && tile_demo_image.loaded;
    int32_t camera_x = 0;
    int32_t camera_y = 0;
    int32_t camera_remainder_x = 0;
    int32_t camera_remainder_y = 0;
    if (tile_demo_image.loaded) {
        const int32_t max_camera_x = (int32_t)tile_demo_image.width - (int32_t)width;
        const int32_t max_camera_y = (int32_t)tile_demo_image.height - (int32_t)height;
        camera_x = max_camera_x > 0 ? max_camera_x / 2 : 0;
        camera_y = max_camera_y > 0 ? max_camera_y / 2 : 0;
    }

    const StrongholdImage *active_image = show_tile_demo ? &tile_demo_image :
        (show_map_preview ? &map_preview_image : &image);
    if (active_image->loaded && renderer.ready) {
        if (show_tile_demo)
            write_quad_vertices_full(renderer.vertices);
        else
            write_quad_vertices(renderer.vertices, active_image->width, active_image->height, width, height);
    }

    char overlay[512];
    build_overlay(overlay, sizeof(overlay), &assets, active_image);

    xsdk_log_write(
        "assets: data=%s core-folders=%u/6",
        assets.data_dir_found ? "found" : "missing",
        (unsigned)assets.core_dirs_found);
    xsdk_log_write(
        "assets: stronghold.mlb=%s entries=%u sample=%s",
        asset_status(assets.mlb_found, assets.mlb_valid),
        (unsigned)assets.mlb_entries,
        assets.mlb_preview[0] != '\0' ? assets.mlb_preview : "(none)");
    xsdk_log_write(
        "assets: sh.tex=%s sections=%u strings=%u sample=%s",
        asset_status(assets.tex_found, assets.tex_valid),
        (unsigned)assets.tex_sections,
        (unsigned)assets.tex_strings,
        assets.tex_preview[0] != '\0' ? assets.tex_preview : "(none)");

    xsdk_log_write(
        "probe: display=%ux%u; active image=%s; Y=terrain X=map; Back=exit",
        (unsigned)width,
        (unsigned)height,
        active_image->loaded ? active_image->path : "(not found)");

    bool input_seen = false;
    bool y_was_down = false;
    bool x_was_down = false;
    bool a_was_down = false;
    bool b_was_down = false;
    bool running = true;
    while (running) {
        uint32_t clear = CLEAR_ARGB;
        INPUT_STATE input = { 0 };

        if (XamInputGetState(0, 0, &input) == ERROR_SUCCESS) {
            input_seen = true;
            if ((input.gamepad.buttons & INPUT_GAMEPAD_BACK) != 0)
                running = false;

            const bool y_down = (input.gamepad.buttons & INPUT_GAMEPAD_Y) != 0;
            const bool x_down = (input.gamepad.buttons & INPUT_GAMEPAD_X) != 0;
            const bool a_down = (input.gamepad.buttons & INPUT_GAMEPAD_A) != 0;
            const bool b_down = (input.gamepad.buttons & INPUT_GAMEPAD_B) != 0;
            const bool toggle_terrain = y_down && !y_was_down && tile_demo_image.loaded;
            const bool toggle_map = x_down && !x_was_down && map_preview_image.loaded;
            const bool show_startup = b_down && !b_was_down && image.loaded;
            const bool recenter_camera = a_down && !a_was_down && tile_demo_image.loaded;

            if (toggle_terrain || toggle_map || show_startup) {
                const NTSTATUS fence_status = xsdk_gpu_wait(
                    xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
                if (NT_SUCCESS(fence_status)) {
                    if (toggle_terrain) {
                        show_tile_demo = !show_tile_demo;
                        if (show_tile_demo)
                            show_map_preview = false;
                        else if (!image.loaded && map_preview_image.loaded)
                            show_map_preview = true;
                    } else if (toggle_map) {
                        show_map_preview = !show_map_preview;
                        if (show_map_preview)
                            show_tile_demo = false;
                        else if (!image.loaded && tile_demo_image.loaded)
                            show_tile_demo = true;
                    } else {
                        show_tile_demo = false;
                        show_map_preview = false;
                    }

                    active_image = show_tile_demo ? &tile_demo_image :
                        (show_map_preview ? &map_preview_image : &image);
                    if (active_image->loaded && renderer.ready) {
                        if (show_tile_demo)
                            write_quad_vertices_full(renderer.vertices);
                        else
                            write_quad_vertices(
                                renderer.vertices,
                                active_image->width,
                                active_image->height,
                                width,
                                height);
                    }
                    build_overlay(overlay, sizeof(overlay), &assets, active_image);
                    xsdk_log_write(
                        "asset view: %s",
                        show_tile_demo ? "GM1 TERRAIN" :
                        (show_map_preview ? "MAP PREVIEW" : "STARTUP ART"));
                } else {
                    xsdk_log_write(
                        "asset view: GPU fence wait failed: 0x%08X",
                        (unsigned)fence_status);
                }
            }
            y_was_down = y_down;
            x_was_down = x_down;
            a_was_down = a_down;
            b_was_down = b_down;

            int32_t max_x = (int32_t)tile_demo_image.width - (int32_t)width;
            int32_t max_y = (int32_t)tile_demo_image.height - (int32_t)height;
            if (max_x < 0)
                max_x = 0;
            if (max_y < 0)
                max_y = 0;
            if (recenter_camera) {
                camera_x = max_x > 0 ? max_x / 2 : 0;
                camera_y = max_y > 0 ? max_y / 2 : 0;
                camera_remainder_x = 0;
                camera_remainder_y = 0;
            }

            if (show_tile_demo) {
                // Trigger pressure adjusts speed continuously: 10 px/frame
                // baseline, up to 30 with RT, down to 4 with LT.
                const int32_t speed = 10 +
                    ((int32_t)input.gamepad.right_trigger * 20) / 255 -
                    ((int32_t)input.gamepad.left_trigger * 6) / 255;
                const int32_t stick_x = shape_stick_axis(input.gamepad.thumb_lx);
                const int32_t stick_y = shape_stick_axis(input.gamepad.thumb_ly);
                // XInput D-pad masks: up=1, down=2, left=4, right=8.
                const uint16_t buttons = input.gamepad.buttons;
                const int32_t dpad_x =
                    ((buttons & 0x0008u) ? 1 : 0) - ((buttons & 0x0004u) ? 1 : 0);
                const int32_t dpad_y =
                    ((buttons & 0x0002u) ? 1 : 0) - ((buttons & 0x0001u) ? 1 : 0);
                const int32_t dpad_scale = (dpad_x && dpad_y) ? 707 : 1000;

                // D-pad is a low-speed digital alternative to the left stick.
                camera_remainder_x += stick_x * speed +
                    dpad_x * 600 * dpad_scale / 1000;
                camera_remainder_y -= stick_y * speed +
                    dpad_y * 600 * dpad_scale / 1000;
                camera_x += camera_remainder_x / 1000;
                camera_y += camera_remainder_y / 1000;
                camera_remainder_x %= 1000;
                camera_remainder_y %= 1000;

                if (camera_x < 0) {
                    camera_x = 0;
                    camera_remainder_x = 0;
                }
                if (camera_y < 0) {
                    camera_y = 0;
                    camera_remainder_y = 0;
                }
                if (camera_x > max_x) {
                    camera_x = max_x;
                    camera_remainder_x = 0;
                }
                if (camera_y > max_y) {
                    camera_y = max_y;
                    camera_remainder_y = 0;
                }
            }
        }

        if (!running)
            break;

        uint32_t address = 0;
        status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("probe: xsdk_present_begin failed: 0x%08X", (unsigned)status);
            break;
        }

        float uv_rect[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        if (show_tile_demo && tile_demo_image.loaded) {
            uv_rect[0] = (float)camera_x / (float)tile_demo_image.width;
            uv_rect[1] = (float)camera_y / (float)tile_demo_image.height;
            uv_rect[2] = (float)(camera_x + (int32_t)width) / (float)tile_demo_image.width;
            uv_rect[3] = (float)(camera_y + (int32_t)height) / (float)tile_demo_image.height;
        }
        draw_frame(&renderer, active_image, address, width, height, overlay, uv_rect, clear);
        xsdk_present_end();
    }

    xsdk_present_close();
    const NTSTATUS fence_status = xsdk_gpu_wait(xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
    if (!NT_SUCCESS(fence_status))
        xsdk_log_write("probe: final GPU fence wait failed: 0x%08X", (unsigned)fence_status);

    release_renderer(&renderer);
    release_image(&image);
    release_image(&map_preview_image);
    release_image(&tile_demo_image);
    xsdk_text_close();