/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

#include "unity.h"
#include "esp_event.h"
#include "esp_littlefs.h"
#include "esp_netif.h"

extern "C" void app_main() {
  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());

  esp_vfs_littlefs_conf_t littlefsConf{
      .base_path = "/littlefs",
      .partition_label = "storage",
      .partition = nullptr,
      // .sdcard = nullptr,
      .blockdev = nullptr,
      .format_if_mount_failed = true,
      .read_only = true,
      .dont_mount = false,
      .grow_on_mount = true};
  ESP_ERROR_CHECK(esp_vfs_littlefs_register(&littlefsConf));

  unity_run_menu();
}