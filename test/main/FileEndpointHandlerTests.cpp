/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "BrilliantESPHttp/server/ServeStatic.hpp"
#include "BrilliantESPHttp/server/Server.hpp"
#include "HttpTestUtils.hpp"
#include "unity.h"

TEST_CASE("File endpoint handler serves LittleFS content",
          "[handlers][file]") {
  brilliant::ESPHttp::Server server;
  TEST_ASSERT_FALSE(server.start());

  TEST_ASSERT_FALSE(server.get(
      "/file",
      brilliant::ESPHttp::serveStatic(
          std::filesystem::path{"/littlefs/served.html"})));
  TEST_ASSERT_FALSE(server.get(
      "/missing-file",
      brilliant::ESPHttp::serveStatic(
          std::filesystem::path{"/littlefs/missing.html"})));

  const brilliant::ESPHttp::StaticContentOptions compressedOptions{
      .contentType = std::string{"text/html"},
      .contentEncoding = std::string{"gzip"}};
  TEST_ASSERT_FALSE(server.get(
      "/compressed",
      brilliant::ESPHttp::serveStatic(
          std::filesystem::path{"/littlefs/served.html.gz"},
          compressedOptions)));

  handler_test::Response response;
  TEST_ASSERT_EQUAL(ESP_OK, handler_test::requestGet("/file", response));
  TEST_ASSERT_EQUAL(200, response.status);
  TEST_ASSERT_EQUAL_STRING("served from LittleFS\n", response.body.c_str());
  TEST_ASSERT_EQUAL_STRING("text/html", response.contentType.c_str());

  response = {};
  TEST_ASSERT_EQUAL(ESP_OK,
                    handler_test::requestGet("/missing-file", response));
  TEST_ASSERT_EQUAL(404, response.status);

  std::ifstream compressedFile("/littlefs/served.html.gz", std::ios::binary);
  TEST_ASSERT_TRUE(compressedFile.good());
  const std::string expectedCompressed{
      std::istreambuf_iterator<char>{compressedFile},
      std::istreambuf_iterator<char>{}};

  response = {};
  TEST_ASSERT_EQUAL(ESP_OK, handler_test::requestGet("/compressed", response));
  TEST_ASSERT_EQUAL(200, response.status);
  TEST_ASSERT_EQUAL_STRING("text/html", response.contentType.c_str());
  TEST_ASSERT_EQUAL_STRING("gzip", response.contentEncoding.c_str());
  TEST_ASSERT_EQUAL(expectedCompressed.size(), response.body.size());
  TEST_ASSERT_EQUAL_MEMORY(expectedCompressed.data(), response.body.data(),
                           expectedCompressed.size());

  TEST_ASSERT_FALSE(server.stop());
}
