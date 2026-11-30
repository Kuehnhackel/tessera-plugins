// Tessera: the camera's MIPI-CSI controller on ESP-IDF 5.5.6 and later (ESPHome 2026.11).
//
// esp_video 2.4.1 opens the controller with the sensor's format as its input (RAW8 or RAW10) and the image
// processor's as its output (YUV420, RGB565): until ESP-IDF 5.5.5 the driver only worked buffer sizes out of the two.
// From 5.5.6 it sets the bridge's own colour conversion up from them, refuses every pair that differs on an ESP32-P4
// before revision 3 and every RAW format on any, and the camera never starts ("CSI: failed to configure format
// conversion", "capture STREAMON failed"): no picture, no video, light level and motion see nothing, on every board
// (a Guition 7-inch and 10.1 and a reTerminal D1001 on ESPHome 2026.11.1, 2026-11-30). The image processor converts,
// so what reaches the bridge is already its output format, and esp_video 2.6.0 says exactly that on these versions
// (its CHANGELOG, "Fixed MIPI-CSI input color on ESP32-P4 revisions below v3.0 with ESP-IDF v5.5.6 or later"). This
// says the same for 2.4.1, at the one call, through the linker (-Wl,--wrap in __init__.py); on an older ESP-IDF the
// call goes through untouched. It can go when the camera moves to esp_video 2.6 (which wants esp_h264 1.4).
#include "esp_cam_ctlr.h"
#include "esp_cam_ctlr_csi.h"
#include "esp_idf_version.h"

extern "C" {

esp_err_t __real_esp_cam_new_csi_ctlr(const esp_cam_ctlr_csi_config_t *config, esp_cam_ctlr_handle_t *ret_handle);

esp_err_t __wrap_esp_cam_new_csi_ctlr(const esp_cam_ctlr_csi_config_t *config, esp_cam_ctlr_handle_t *ret_handle) {
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 5, 6)
  if (config != nullptr && config->input_data_color_type != config->output_data_color_type) {
    esp_cam_ctlr_csi_config_t same = *config;
    same.input_data_color_type = same.output_data_color_type;
    return __real_esp_cam_new_csi_ctlr(&same, ret_handle);
  }
#endif
  return __real_esp_cam_new_csi_ctlr(config, ret_handle);
}

}  // extern "C"
