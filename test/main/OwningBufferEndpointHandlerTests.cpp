/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

#include <string>
#include <utility>

#include "BrilliantESPHttp/server/ServeStatic.hpp"
#include "BrilliantESPHttp/server/Server.hpp"
#include "HttpTestUtils.hpp"
#include "unity.h"

TEST_CASE("Owning buffer endpoint handler retains its content",
          "[handlers][owning-buffer]") {
  using brilliant::ESPHttp::serveStatic;
  using brilliant::ESPHttp::StaticContentOptions;

  brilliant::ESPHttp::Server server;
  TEST_ASSERT_FALSE(server.start());

  const std::string content(1600, 'o');
  auto bytes = handler_test::bytesFrom(content);
  const StaticContentOptions options{.contentType = std::string{"text/plain"},
                                     .contentEncoding = std::nullopt};
  TEST_ASSERT_FALSE(
      server.get("/owning", serveStatic(std::move(bytes), options)));

  const std::string chunkContent(1024, 'o');
  auto chunkBytes = handler_test::bytesFrom(chunkContent);
  TEST_ASSERT_FALSE(
      server.get("/owning-chunk",
                 serveStatic(std::move(chunkBytes), options)));
  auto emptyBytes = handler_test::bytesFrom(std::string_view{});
  TEST_ASSERT_FALSE(
      server.get("/owning-empty",
                 serveStatic(std::move(emptyBytes), options)));

  handler_test::Response response;
  TEST_ASSERT_EQUAL(ESP_OK, handler_test::requestGet("/owning", response));
  TEST_ASSERT_EQUAL(200, response.status);
  TEST_ASSERT_EQUAL_STRING(content.c_str(), response.body.c_str());
  TEST_ASSERT_EQUAL_STRING("text/plain", response.contentType.c_str());

  response = {};
  TEST_ASSERT_EQUAL(ESP_OK,
                    handler_test::requestGet("/owning-chunk", response));
  TEST_ASSERT_EQUAL(200, response.status);
  TEST_ASSERT_EQUAL_STRING(chunkContent.c_str(), response.body.c_str());

  response = {};
  TEST_ASSERT_EQUAL(ESP_OK,
                    handler_test::requestGet("/owning-empty", response));
  TEST_ASSERT_EQUAL(200, response.status);
  TEST_ASSERT_EQUAL(0, response.body.size());

  TEST_ASSERT_FALSE(server.stop());
}
