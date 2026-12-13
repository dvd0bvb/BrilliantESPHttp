/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

#include "StreamEndpointHandler.hpp"

#include <vector>

#include "BrilliantESPHttp/server/ServeStatic.hpp"
#include "esp_err.h"
#include "esp_http_server.h"

namespace brilliant::ESPHttp {

  StreamEndpointHandler::StreamEndpointHandler(StaticContentOptions options)
      : _options(std::move(options)) {}

  auto StreamEndpointHandler::handle(httpd_req_t* req, std::istream& is)
      -> esp_err_t {
    if (is) {
      if (_options.contentType) {
        if (const auto ret =
                httpd_resp_set_type(req, _options.contentType->c_str());
            ret != ESP_OK) {
          return httpd_resp_send_err(
              req, HTTPD_500_INTERNAL_SERVER_ERROR,
              "Failed to configure response content type.");
        }
      }
      if (_options.contentEncoding) {
        if (const auto ret = httpd_resp_set_hdr(
                req, "Content-Encoding", _options.contentEncoding->c_str());
            ret != ESP_OK) {
          return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                     "Failed to configure content encoding.");
        }
      }

      std::vector<char> buffer(1024);
      bool responseStarted = false;

      while (true) {
        is.read(buffer.data(), buffer.size());
        const auto bytesRead = is.gcount();

        // EOF is normal. A bad stream, or failure without EOF, is a read error.
        if (is.bad() || (is.fail() && !is.eof())) {
          if (!responseStarted) {
            // Nothing has been sent yet, so we can still send an HTTP error response.
            return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                       "Failed to read response content.");
          }

          // Headers/body have already started. Bail out
          return ESP_FAIL;
        }

        if (bytesRead > 0) {
          if (const auto ret =
                  httpd_resp_send_chunk(req, buffer.data(), bytesRead);
              ret != ESP_OK) {
            return ret;
          }
          responseStarted = true;
        }

        if (is.eof()) {
          break;
        }
      }
      // need to call with length 0 to complete
      return httpd_resp_send_chunk(req, buffer.data(), 0);
    } else {
      return httpd_resp_send_404(req);
    }
  }

}  // namespace brilliant::ESPHttp