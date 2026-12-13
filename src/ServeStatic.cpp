/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

#include "BrilliantESPHttp/server/ServeStatic.hpp"

#include <memory>

#include "BrilliantESPHttp/server/EndpointHandler.hpp"
#include "BufferEndpointHandler.hpp"
#include "FileEndpointHandler.hpp"

namespace brilliant::ESPHttp {

  auto serveStatic(const std::filesystem::path& path,
                   const StaticContentOptions& options)
      -> std::unique_ptr<EndpointHandler> {
    auto opts = options;
    if (!opts.contentType) {
      auto extension = path.extension();
      if (extension.compare(".js") == 0) {
        opts.contentType = "text/javascript";
      } else if (extension.compare(".html") == 0) {
        opts.contentType = "text/html";
      } else if (extension.compare(".css") == 0) {
        opts.contentType = "text/css";
      }
    }
    return std::make_unique<FileEndpointHandler>(path, std::move(opts));
  }

  auto serveStatic(std::span<const std::byte> content,
                   const StaticContentOptions& options)
      -> std::unique_ptr<EndpointHandler> {
    return std::make_unique<BufferEndpointHandler>(content, std::move(options));
  }

  auto serveStatic(std::vector<std::byte> content,
                   const StaticContentOptions& options)
      -> std::unique_ptr<EndpointHandler> {
    return std::make_unique<OwningBufferEndpointHandler>(std::move(content),
                                                         std::move(options));
  }

}  // namespace brilliant::ESPHttp