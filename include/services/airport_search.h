#pragma once

#include <cstddef>

namespace services::airport_search {

/** Longest search query kept (characters, without the NUL). */
constexpr size_t kMaxQueryLen = 16;

/**
 * Airport search match: true when every space-separated word of `query`
 * appears, ignoring case, somewhere in the airport's ident or name ("sea"
 * finds KSEA, "san fran" and "fran san" both find KSFO). An empty or
 * all-space query matches every airport. Pure: no Arduino dependencies.
 */
bool matches(const char* ident, const char* name, const char* query);

}  // namespace services::airport_search
