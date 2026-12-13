/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

#include "BrilliantESPHttp/server/Server.hpp"
#include "HttpTestUtils.hpp"
#include "unity.h"

TEST_CASE("Generic endpoint handler sends callback response",
          "[handlers][generic]") {
  brilliant::ESPHttp::Server server;
  TEST_ASSERT_FALSE(server.start());

  TEST_ASSERT_FALSE(server.get("/generic", [](httpd_req_t* request) {
    return httpd_resp_send(request, "generic handler",
                           HTTPD_RESP_USE_STRLEN);
  }));

  handler_test::Response response;
  TEST_ASSERT_EQUAL(ESP_OK, handler_test::requestGet("/generic", response));
  TEST_ASSERT_EQUAL(200, response.status);
  TEST_ASSERT_EQUAL_STRING("generic handler", response.body.c_str());

  TEST_ASSERT_FALSE(server.stop());
}
