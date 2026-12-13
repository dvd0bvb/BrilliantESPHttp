/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

/**
 * @file ServeStatic.hpp
 * @brief Static file and byte-buffer endpoint factories.
 */

#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "BrilliantESPHttp/server/EndpointHandler.hpp"

namespace brilliant::ESPHttp {

  /**
   * @brief Optional response headers for static content.
   */
  struct StaticContentOptions {
    /**
     * @brief Content-Type response value.
     *
     * When omitted for a file path, a type is inferred for .js, .html, and
     * .css files. Buffer content has no inferred type.
     */
    std::optional<std::string> contentType;

    /** @brief Optional Content-Encoding response value, such as "gzip". */
    std::optional<std::string> contentEncoding;
  };

  /**
   * @brief Creates an endpoint serving a file from the filesystem.
   * @param filePath Filesystem path of the file to serve.
   * @param options Optional response content type and encoding.
   * @return An endpoint handler owning the file path.
   */
  auto serveStatic(const std::filesystem::path& filePath,
                   const StaticContentOptions& options = {})
      -> std::unique_ptr<EndpointHandler>;

  /**
   * @brief Creates an endpoint serving a non-owning view of a byte buffer.
   *
   * The caller must keep the referenced storage alive while the endpoint may
   * serve requests.
   * @param content Byte buffer to serve.
   * @param options Response content type and encoding.
   * @return An endpoint handler referring to the supplied buffer.
   */
  auto serveStatic(std::span<const std::byte> content,
                   const StaticContentOptions& options)
      -> std::unique_ptr<EndpointHandler>;

  /**
   * @brief Creates an endpoint that owns a byte buffer.
   * @param content Byte buffer to copy or move into the endpoint.
   * @param options Response content type and encoding.
   * @return An endpoint handler owning the supplied buffer.
   */
  auto serveStatic(std::vector<std::byte> content,
                   const StaticContentOptions& options)
      -> std::unique_ptr<EndpointHandler>;

}  // namespace brilliant::ESPHttp
