/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

#include <cstddef>
#include <span>
#include <string>

#include "BrilliantESPHttp/server/ServeStatic.hpp"
#include "BrilliantESPHttp/server/Server.hpp"
#include "HttpTestUtils.hpp"
#include "unity.h"

TEST_CASE("Buffer endpoint handler serves span content", "[handlers][buffer]") {
  using brilliant::ESPHttp::serveStatic;
  using brilliant::ESPHttp::StaticContentOptions;

  brilliant::ESPHttp::Server server;
  TEST_ASSERT_FALSE(server.start());

  const std::string content = "span buffer content";
  auto bytes = handler_test::bytesFrom(content);
  const StaticContentOptions options{.contentType = std::string{"text/plain"},
                                     .contentEncoding = std::nullopt};
  TEST_ASSERT_FALSE(server.get(
      "/span",
      serveStatic(std::span<const std::byte>{bytes.data(), bytes.size()},
                  options)));

  const std::string chunkContent(1024, 'b');
  auto chunkBytes = handler_test::bytesFrom(chunkContent);
  TEST_ASSERT_FALSE(server.get(
      "/span-chunk",
      serveStatic(std::span<const std::byte>{chunkBytes.data(),
                                             chunkBytes.size()},
                  options)));
  TEST_ASSERT_FALSE(
      server.get("/span-empty", serveStatic(std::span<const std::byte>{},
                                            options)));

  handler_test::Response response;
  TEST_ASSERT_EQUAL(ESP_OK, handler_test::requestGet("/span", response));
  TEST_ASSERT_EQUAL(200, response.status);
  TEST_ASSERT_EQUAL_STRING(content.c_str(), response.body.c_str());
  TEST_ASSERT_EQUAL_STRING("text/plain", response.contentType.c_str());

  response = {};
  TEST_ASSERT_EQUAL(ESP_OK, handler_test::requestGet("/span-chunk", response));
  TEST_ASSERT_EQUAL(200, response.status);
  TEST_ASSERT_EQUAL_STRING(chunkContent.c_str(), response.body.c_str());

  response = {};
  TEST_ASSERT_EQUAL(ESP_OK, handler_test::requestGet("/span-empty", response));
  TEST_ASSERT_EQUAL(200, response.status);
  TEST_ASSERT_EQUAL(0, response.body.size());

  TEST_ASSERT_FALSE(server.stop());
}
