idf_component_register(
    SRCS
        "display_main.c"
        "drivers/phx_display.c"
        "drivers/phx_display_lcdcam.c"
        "drivers/phx_touch.c"
        "ui/phx_i18n.c"
        "ui/phx_touch_router.c"
        "ui/phx_circular_menu.c"
        "ui/phx_a11y.c"
        "ui/phx_ui.c"
        "ota/phx_display_ota.c"
        "../../shared_protocol/phoenix_envelope.c"
        "../../shared_protocol/phx_progress.c"
    INCLUDE_DIRS
        "."
        "drivers"
        "ui"
        "ota"
        "../../shared_protocol"
    REQUIRES driver esp_timer nvs_flash app_update esp_partition mbedtls
)

